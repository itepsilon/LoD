#include "BattleProgression.h"
#include "BattleMastery.h"

namespace
{
	constexpr int32 LevelXPThresholds[BattleRules::MaxHeroLevel] = {
		0, 150, 360, 650, 1020, 1480, 2040, 2700, 3480, 4380
	};

	const FBattleItemSpec* FindCatalogItem(const TArray<FBattleItemSpec>& InCatalog, FName InId)
	{
		return InCatalog.FindByPredicate([InId](const FBattleItemSpec& Spec) { return Spec.Id == InId; });
	}

	FName FirstUnlockedChainId(const FHeroCampaignSpec& InSpec, int32 InLevel)
	{
		for (const FChainUnlockEntry& Entry : InSpec.Chains)
		{
			if (!Entry.ChainId.IsNone() && InLevel >= Entry.UnlockLevel)
			{
				return Entry.ChainId;
			}
		}
		return InSpec.Chains.IsEmpty() ? NAME_None : InSpec.Chains[0].ChainId;
	}
}

int32 FBattleProgression::XPForLevel(int32 InLevel)
{
	const int32 Clamped = FMath::Clamp(InLevel, 1, BattleRules::MaxHeroLevel);
	return LevelXPThresholds[Clamped - 1];
}

int32 FBattleProgression::LevelForXP(int32 InXP)
{
	const int32 SafeXP = FMath::Max(0, InXP);
	int32 Level = 1;
	for (int32 Candidate = 2; Candidate <= BattleRules::MaxHeroLevel; ++Candidate)
	{
		if (SafeXP >= LevelXPThresholds[Candidate - 1])
		{
			Level = Candidate;
		}
		else
		{
			break;
		}
	}
	return Level;
}

FCombatantStats FBattleProgression::ComputeScaledStats(const FCombatantStats& InBaseStats, int32 InLevel)
{
	const int32 ClampedLevel = FMath::Clamp(InLevel, 1, BattleRules::MaxHeroLevel);
	const int32 LevelDelta = ClampedLevel - 1;
	const float Scale = 1.0f + 0.08f * static_cast<float>(LevelDelta);

	FCombatantStats Out;
	Out.MaxHP = FMath::Max(1, FMath::RoundToInt(static_cast<float>(InBaseStats.MaxHP) * Scale));
	Out.Attack = FMath::Max(0, FMath::RoundToInt(static_cast<float>(InBaseStats.Attack) * Scale));
	Out.Defense = FMath::Max(0, FMath::RoundToInt(static_cast<float>(InBaseStats.Defense) * Scale));
	Out.Speed = FMath::Max(1, InBaseStats.Speed + (LevelDelta / 2));
	Out.MaxMP = (InBaseStats.MaxMP > 0)
		? FMath::Max(1, FMath::RoundToInt(static_cast<float>(InBaseStats.MaxMP) * Scale))
		: 0;
	return Out;
}

int32 FBattleProgression::GetMasteryRank(int32 InCompletions)
{
	return FBattleMastery::LevelForCompletions(FMath::Max(0, InCompletions));
}

int32 FBattleProgression::NextMasteryThreshold(int32 InCompletions)
{
	const int32 Safe = FMath::Max(0, InCompletions);
	for (int32 Threshold : BattleRules::MasteryThresholds)
	{
		if (Safe < Threshold)
		{
			return Threshold;
		}
	}
	return 0;
}

FCampaignState FBattleProgression::MakeInitialState(
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleInventorySlot>& InStartingInventory)
{
	FCampaignState State;
	State.Party.Reserve(InHeroes.Num());
	for (const FHeroCampaignSpec& HeroSpec : InHeroes)
	{
		FHeroProgressState& Hero = State.Party.AddDefaulted_GetRef();
		Hero.HeroId = HeroSpec.HeroId;
		Hero.Level = 1;
		Hero.XP = 0;
		const FCombatantStats Lv1Stats = ComputeScaledStats(HeroSpec.BaseStats, 1);
		Hero.CurrentHP = Lv1Stats.MaxHP;
		Hero.CurrentMP = Lv1Stats.MaxMP;
		Hero.CurrentSpirit = 0;
		Hero.EquippedChainId = FirstUnlockedChainId(HeroSpec, 1);
	}

	for (const FBattleInventorySlot& Slot : InStartingInventory)
	{
		AddItemsToPouch(State.Inventory, Slot.ItemId, Slot.Quantity);
	}
	State.ActiveEncounterIndex = 0;
	return State;
}

int32 FBattleProgression::TotalPouchCount(const TArray<FBattleInventorySlot>& InInventory)
{
	int32 Total = 0;
	for (const FBattleInventorySlot& Slot : InInventory)
	{
		Total += FMath::Max(0, Slot.Quantity);
	}
	return Total;
}

int32 FBattleProgression::AddItemsToPouch(
	TArray<FBattleInventorySlot>& InOutInventory,
	FName InItemId,
	int32 InQuantity)
{
	if (InItemId.IsNone() || InQuantity <= 0)
	{
		return 0;
	}
	const int32 RemainingCapacity = FMath::Max(0, BattleRules::MaxPouchItems - TotalPouchCount(InOutInventory));
	const int32 Granted = FMath::Min(InQuantity, RemainingCapacity);
	if (Granted <= 0)
	{
		return 0;
	}

	for (FBattleInventorySlot& Slot : InOutInventory)
	{
		if (Slot.ItemId == InItemId)
		{
			Slot.Quantity += Granted;
			return Granted;
		}
	}
	InOutInventory.Add(FBattleInventorySlot{ InItemId, Granted });
	return Granted;
}

bool FBattleProgression::IsChainUnlocked(
	const FHeroCampaignSpec& InSpec,
	const FHeroProgressState& InHeroState,
	FName InChainId)
{
	for (const FChainUnlockEntry& Entry : InSpec.Chains)
	{
		if (Entry.ChainId == InChainId)
		{
			return InHeroState.Level >= Entry.UnlockLevel;
		}
	}
	return false;
}

bool FBattleProgression::IsSpellUnlocked(
	const FHeroCampaignSpec& InSpec,
	const FHeroProgressState& InHeroState,
	FName InSpellId)
{
	if (InSpellId.IsNone())
	{
		return false;
	}
	for (const FSpellUnlockEntry& Entry : InSpec.Spells)
	{
		if (Entry.SpellId == InSpellId)
		{
			return InHeroState.Level >= Entry.UnlockLevel;
		}
	}
	return false;
}

bool FBattleProgression::EquipChainStrike(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	int32 InHeroIndex,
	FName InChainId)
{
	if (!InOutState.Party.IsValidIndex(InHeroIndex) || !InSpecs.IsValidIndex(InHeroIndex))
	{
		return false;
	}
	if (!IsChainUnlocked(InSpecs[InHeroIndex], InOutState.Party[InHeroIndex], InChainId))
	{
		return false;
	}
	InOutState.Party[InHeroIndex].EquippedChainId = InChainId;
	return true;
}

bool FBattleProgression::IsEncounterUnlocked(
	const FCampaignState& InState,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	int32 InEncounterIndex)
{
	if (!InEncounters.IsValidIndex(InEncounterIndex))
	{
		return false;
	}
	if (InEncounterIndex == 0)
	{
		return true;
	}
	return InState.ClearedEncounters.Contains(InEncounters[InEncounterIndex - 1].EncounterId);
}

void FBattleProgression::ApplyBattleVictory(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const FBattleSimulation& InFinishedSim,
	int32 InEarnedXP,
	const TArray<FEncounterDropSpec>& InDrops,
	FName InClearedEncounterId,
	FVictorySummary& OutSummary)
{
	OutSummary = FVictorySummary();
	const int32 SafeXP = FMath::Max(0, InEarnedXP);
	OutSummary.EarnedXP = SafeXP;

	if (!InClearedEncounterId.IsNone())
	{
		OutSummary.bFirstClearOfEncounter = !InOutState.ClearedEncounters.Contains(InClearedEncounterId);
		InOutState.ClearedEncounters.Add(InClearedEncounterId);
	}

	// Sync remaining battle pouch before applying Victory drops
	InOutState.Inventory = InFinishedSim.GetInventory();

	for (int32 HeroIdx = 0; HeroIdx < InOutState.Party.Num() && HeroIdx < InSpecs.Num(); ++HeroIdx)
	{
		FHeroProgressState& HeroState = InOutState.Party[HeroIdx];
		const FHeroCampaignSpec& HeroSpec = InSpecs[HeroIdx];
		FHeroVictoryDelta& Delta = OutSummary.HeroDeltas.AddDefaulted_GetRef();
		Delta.HeroId = HeroState.HeroId;
		Delta.OldLevel = HeroState.Level;
		Delta.OldStats = ComputeScaledStats(HeroSpec.BaseStats, HeroState.Level);
		Delta.UsedChainId = HeroState.EquippedChainId;

		// Match combatant in finished simulation by HeroId
		int32 SimIndex = INDEX_NONE;
		for (int32 Idx = 0; Idx < InFinishedSim.NumCombatants(); ++Idx)
		{
			const FCombatantState& CS = InFinishedSim.GetCombatant(Idx);
			if (CS.Setup.Side == EBattleSide::Party && CS.Setup.Id == HeroState.HeroId)
			{
				SimIndex = Idx;
				break;
			}
		}

		if (SimIndex != INDEX_NONE)
		{
			const FCombatantState& CS = InFinishedSim.GetCombatant(SimIndex);
			const FName UsedChain = CS.Setup.ChainStrike.Id.IsNone() ? HeroState.EquippedChainId : CS.Setup.ChainStrike.Id;
			Delta.UsedChainId = UsedChain;
			const int32 OldCompletions = UsedChain.IsNone() ? 0 : HeroState.ChainCompletions.FindRef(UsedChain);
			const int32 NewCompletions = FMath::Max(OldCompletions, CS.ChainStrikeCompletions);
			if (!UsedChain.IsNone())
			{
				HeroState.ChainCompletions.Add(UsedChain, NewCompletions);
			}
			Delta.OldMasteryRank = GetMasteryRank(OldCompletions);
			Delta.NewMasteryRank = GetMasteryRank(NewCompletions);

			if (CS.HP <= 0)
			{
				HeroState.CurrentHP = 1;
				Delta.bRevivedFromKO = true;
			}
			else
			{
				HeroState.CurrentHP = FMath::Clamp(CS.HP, 1, Delta.OldStats.MaxHP);
			}
			HeroState.CurrentMP = FMath::Clamp(CS.MP, 0, Delta.OldStats.MaxMP);
			HeroState.CurrentSpirit = FMath::Clamp(CS.Spirit, 0, BattleRules::MaxSpirit);
		}
		else
		{
			const int32 OldCompletions = HeroState.ChainCompletions.FindRef(HeroState.EquippedChainId);
			Delta.OldMasteryRank = GetMasteryRank(OldCompletions);
			Delta.NewMasteryRank = Delta.OldMasteryRank;
			HeroState.CurrentMP = FMath::Clamp(HeroState.CurrentMP, 0, Delta.OldStats.MaxMP);
		}

		HeroState.XP += SafeXP;
		HeroState.Level = LevelForXP(HeroState.XP);
		Delta.NewLevel = HeroState.Level;
		Delta.NewStats = ComputeScaledStats(HeroSpec.BaseStats, HeroState.Level);

		if (Delta.NewLevel > Delta.OldLevel)
		{
			const int32 HPDelta = FMath::Max(0, Delta.NewStats.MaxHP - Delta.OldStats.MaxHP);
			HeroState.CurrentHP = FMath::Clamp(HeroState.CurrentHP + HPDelta, 1, Delta.NewStats.MaxHP);
			const int32 MPDelta = FMath::Max(0, Delta.NewStats.MaxMP - Delta.OldStats.MaxMP);
			HeroState.CurrentMP = FMath::Clamp(HeroState.CurrentMP + MPDelta, 0, Delta.NewStats.MaxMP);

			for (const FChainUnlockEntry& ChainEntry : HeroSpec.Chains)
			{
				if (ChainEntry.UnlockLevel > Delta.OldLevel && ChainEntry.UnlockLevel <= Delta.NewLevel)
				{
					Delta.UnlockedChains.Add(ChainEntry.ChainId);
				}
			}
			for (const FSpellUnlockEntry& SpellEntry : HeroSpec.Spells)
			{
				if (!SpellEntry.SpellId.IsNone() && SpellEntry.UnlockLevel > Delta.OldLevel && SpellEntry.UnlockLevel <= Delta.NewLevel)
				{
					Delta.UnlockedSpells.Add(SpellEntry.SpellId);
				}
			}
		}
		else
		{
			HeroState.CurrentHP = FMath::Clamp(HeroState.CurrentHP, 1, Delta.NewStats.MaxHP);
			HeroState.CurrentMP = FMath::Clamp(HeroState.CurrentMP, 0, Delta.NewStats.MaxMP);
		}
	}

	for (const FEncounterDropSpec& Drop : InDrops)
	{
		if (Drop.ItemId.IsNone() || Drop.Quantity <= 0)
		{
			continue;
		}
		const int32 Granted = AddItemsToPouch(InOutState.Inventory, Drop.ItemId, Drop.Quantity);
		if (Granted > 0)
		{
			OutSummary.GrantedDrops.Add(FGrantedItemDrop{ Drop.ItemId, Granted });
		}
		OutSummary.OverflowItemCount += (Drop.Quantity - Granted);
	}
}

bool FBattleProgression::CanUseCampItem(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	int32 InSlotIndex,
	int32 InTargetHeroIndex)
{
	if (!InState.Inventory.IsValidIndex(InSlotIndex) || InState.Inventory[InSlotIndex].Quantity <= 0)
	{
		return false;
	}
	const FBattleItemSpec* Spec = FindCatalogItem(InCatalog, InState.Inventory[InSlotIndex].ItemId);
	if (!Spec)
	{
		return false;
	}
	if (Spec->Effect == EBattleItemEffect::HealHP)
	{
		if (!InState.Party.IsValidIndex(InTargetHeroIndex) || !InSpecs.IsValidIndex(InTargetHeroIndex))
		{
			return false;
		}
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InState.Party[InTargetHeroIndex].Level);
		return InState.Party[InTargetHeroIndex].CurrentHP < Stats.MaxHP;
	}
	if (Spec->Effect == EBattleItemEffect::PartyHealHP)
	{
		for (int32 Idx = 0; Idx < InState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
		{
			const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InState.Party[Idx].Level);
			if (InState.Party[Idx].CurrentHP < Stats.MaxHP)
			{
				return true;
			}
		}
	}
	if (Spec->Effect == EBattleItemEffect::RestoreMP)
	{
		if (!InState.Party.IsValidIndex(InTargetHeroIndex) || !InSpecs.IsValidIndex(InTargetHeroIndex))
		{
			return false;
		}
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InState.Party[InTargetHeroIndex].Level);
		return Stats.MaxMP > 0 && InState.Party[InTargetHeroIndex].CurrentMP < Stats.MaxMP;
	}
	return false;
}

bool FBattleProgression::UseCampItem(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	int32 InSlotIndex,
	int32 InTargetHeroIndex)
{
	if (!CanUseCampItem(InOutState, InSpecs, InCatalog, InSlotIndex, InTargetHeroIndex))
	{
		return false;
	}
	const FBattleItemSpec Spec = *FindCatalogItem(InCatalog, InOutState.Inventory[InSlotIndex].ItemId);
	--InOutState.Inventory[InSlotIndex].Quantity;
	if (InOutState.Inventory[InSlotIndex].Quantity <= 0)
	{
		InOutState.Inventory.RemoveAt(InSlotIndex);
	}

	if (Spec.Effect == EBattleItemEffect::HealHP)
	{
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InOutState.Party[InTargetHeroIndex].Level);
		InOutState.Party[InTargetHeroIndex].CurrentHP = FMath::Min(Stats.MaxHP, InOutState.Party[InTargetHeroIndex].CurrentHP + Spec.Potency);
	}
	else if (Spec.Effect == EBattleItemEffect::PartyHealHP)
	{
		for (int32 Idx = 0; Idx < InOutState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
		{
			const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InOutState.Party[Idx].Level);
			InOutState.Party[Idx].CurrentHP = FMath::Min(Stats.MaxHP, InOutState.Party[Idx].CurrentHP + Spec.Potency);
		}
	}
	else if (Spec.Effect == EBattleItemEffect::RestoreMP)
	{
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InOutState.Party[InTargetHeroIndex].Level);
		InOutState.Party[InTargetHeroIndex].CurrentMP = FMath::Clamp(
			InOutState.Party[InTargetHeroIndex].CurrentMP + Spec.Potency,
			0,
			Stats.MaxMP);
	}
	return true;
}

void FBattleProgression::RestAtCamp(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs)
{
	for (int32 Idx = 0; Idx < InOutState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
	{
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InOutState.Party[Idx].Level);
		InOutState.Party[Idx].CurrentHP = Stats.MaxHP;
		InOutState.Party[Idx].CurrentMP = Stats.MaxMP;
	}
}

void FBattleProgression::SanitizeLoadedState(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters)
{
	TArray<FHeroProgressState> SanitizedParty;
	SanitizedParty.Reserve(InSpecs.Num());
	for (const FHeroCampaignSpec& Spec : InSpecs)
	{
		const FHeroProgressState* Existing = InOutState.Party.FindByPredicate(
			[&Spec](const FHeroProgressState& H) { return H.HeroId == Spec.HeroId; });
		FHeroProgressState Hero;
		Hero.HeroId = Spec.HeroId;
		if (Existing)
		{
			Hero.XP = FMath::Max(0, Existing->XP);
			Hero.Level = LevelForXP(Hero.XP);
			const FCombatantStats Scaled = ComputeScaledStats(Spec.BaseStats, Hero.Level);
			Hero.CurrentHP = FMath::Clamp(Existing->CurrentHP, 1, Scaled.MaxHP);
			Hero.CurrentMP = (Existing->CurrentMP < 0)
				? Scaled.MaxMP
				: FMath::Clamp(Existing->CurrentMP, 0, Scaled.MaxMP);
			Hero.CurrentSpirit = FMath::Clamp(Existing->CurrentSpirit, 0, BattleRules::MaxSpirit);
			Hero.EquippedChainId = IsChainUnlocked(Spec, Hero, Existing->EquippedChainId)
				? Existing->EquippedChainId
				: FirstUnlockedChainId(Spec, Hero.Level);
			for (const TPair<FName, int32>& Pair : Existing->ChainCompletions)
			{
				if (!Pair.Key.IsNone() && Pair.Value > 0)
				{
					Hero.ChainCompletions.Add(Pair.Key, Pair.Value);
				}
			}
		}
		else
		{
			Hero.Level = 1;
			Hero.XP = 0;
			const FCombatantStats Lv1Stats = ComputeScaledStats(Spec.BaseStats, 1);
			Hero.CurrentHP = Lv1Stats.MaxHP;
			Hero.CurrentMP = Lv1Stats.MaxMP;
			Hero.CurrentSpirit = 0;
			Hero.EquippedChainId = FirstUnlockedChainId(Spec, 1);
		}
		SanitizedParty.Add(MoveTemp(Hero));
	}
	InOutState.Party = MoveTemp(SanitizedParty);

	TArray<FBattleInventorySlot> SanitizedInv;
	for (const FBattleInventorySlot& Slot : InOutState.Inventory)
	{
		if (FindCatalogItem(InCatalog, Slot.ItemId) != nullptr && Slot.Quantity > 0)
		{
			AddItemsToPouch(SanitizedInv, Slot.ItemId, Slot.Quantity);
		}
	}
	InOutState.Inventory = MoveTemp(SanitizedInv);

	TSet<FName> ValidEncounterIds;
	for (const FEncounterCampaignSpec& Enc : InEncounters)
	{
		ValidEncounterIds.Add(Enc.EncounterId);
	}
	for (auto It = InOutState.ClearedEncounters.CreateIterator(); It; ++It)
	{
		if (!ValidEncounterIds.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}

	if (!IsEncounterUnlocked(InOutState, InEncounters, InOutState.ActiveEncounterIndex))
	{
		InOutState.ActiveEncounterIndex = 0;
	}
}
