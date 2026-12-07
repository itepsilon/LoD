#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
	EBattleItemEffect ToCoreItemEffect(EBattleConsumableEffect InEffect)
	{
		switch (InEffect)
		{
		case EBattleConsumableEffect::HealHP:
			return EBattleItemEffect::HealHP;
		case EBattleConsumableEffect::RestoreSpirit:
			return EBattleItemEffect::RestoreSpirit;
		case EBattleConsumableEffect::ReviveAlly:
			return EBattleItemEffect::ReviveAlly;
		case EBattleConsumableEffect::PartyHealHP:
			return EBattleItemEffect::PartyHealHP;
		case EBattleConsumableEffect::RestoreMP:
			return EBattleItemEffect::RestoreMP;
		}
		return EBattleItemEffect::HealHP;
	}

	FName EffectiveChainId(const UChainStrikeDefinition* InChain)
	{
		if (!InChain)
		{
			return NAME_None;
		}
		return InChain->ChainId.IsNone() ? InChain->GetFName() : InChain->ChainId;
	}

	FName EffectiveHeroId(const UCombatantDefinition* InHero)
	{
		if (!InHero)
		{
			return NAME_None;
		}
		return InHero->CombatantId.IsNone() ? InHero->GetFName() : InHero->CombatantId;
	}
}

FBattleItemSpec UBattleItemDefinition::ToCore() const
{
	FBattleItemSpec Spec;
	Spec.Id = EffectiveId();
	Spec.Effect = ToCoreItemEffect(Effect);
	Spec.Potency = Potency;
	return Spec;
}

void UCampaignDefinition::ClearAll()
{
	Heroes.Reset();
	Items.Reset();
	StartingInventory.Reset();
	Encounters.Reset();
}

void UCampaignDefinition::AddItem(UBattleItemDefinition* InItem)
{
	if (InItem)
	{
		Items.AddUnique(InItem);
	}
}

void UCampaignDefinition::AddStartingItem(UBattleItemDefinition* InItem, int32 InQuantity)
{
	if (InItem && InQuantity > 0)
	{
		FCampaignItemStackDef Stack;
		Stack.Item = InItem;
		Stack.Quantity = InQuantity;
		StartingInventory.Add(Stack);
	}
}

void UCampaignDefinition::AddHeroEntry(
	UCombatantDefinition* InHero,
	const TArray<UChainStrikeDefinition*>& InChains,
	const TArray<int32>& InUnlockLevels)
{
	if (!InHero)
	{
		return;
	}

	FHeroCampaignEntry Entry;
	Entry.Hero = InHero;
	Entry.ChainUnlocks.Reserve(InChains.Num());
	for (int32 ChainIdx = 0; ChainIdx < InChains.Num(); ++ChainIdx)
	{
		if (!InChains[ChainIdx])
		{
			continue;
		}
		FHeroChainUnlockDef Unlock;
		Unlock.ChainStrike = InChains[ChainIdx];
		Unlock.UnlockLevel = InUnlockLevels.IsValidIndex(ChainIdx)
			? FMath::Clamp(InUnlockLevels[ChainIdx], 1, BattleRules::MaxHeroLevel)
			: 1;
		Entry.ChainUnlocks.Add(Unlock);
	}
	Heroes.Add(MoveTemp(Entry));
}

void UCampaignDefinition::SetHeroSpellUnlocks(
	int32 InHeroIndex,
	const TArray<UBattleSpellDefinition*>& InSpells,
	const TArray<int32>& InUnlockLevels)
{
	if (!Heroes.IsValidIndex(InHeroIndex))
	{
		return;
	}

	FHeroCampaignEntry& Entry = Heroes[InHeroIndex];
	Entry.SpellUnlocks.Reset();
	Entry.SpellUnlocks.Reserve(InSpells.Num());
	for (int32 SpellIdx = 0; SpellIdx < InSpells.Num(); ++SpellIdx)
	{
		if (!InSpells[SpellIdx])
		{
			continue;
		}
		FHeroSpellUnlockDef Unlock;
		Unlock.Spell = InSpells[SpellIdx];
		Unlock.UnlockLevel = InUnlockLevels.IsValidIndex(SpellIdx)
			? FMath::Clamp(InUnlockLevels[SpellIdx], 1, BattleRules::MaxHeroLevel)
			: 1;
		Entry.SpellUnlocks.Add(Unlock);
	}
}

void UCampaignDefinition::AddEncounterEntry(
	FName InEncounterId,
	const FText& InDisplayName,
	int32 InRecommendedLevel,
	UBattleEncounterDefinition* InEncounter,
	const TArray<UBattleItemDefinition*>& InDropItems,
	const TArray<int32>& InDropQuantities)
{
	FCampaignEncounterEntry Entry;
	Entry.EncounterId = InEncounterId;
	Entry.DisplayName = InDisplayName;
	Entry.RecommendedLevel = FMath::Max(1, InRecommendedLevel);
	Entry.Encounter = InEncounter;
	Entry.GuaranteedDrops.Reserve(InDropItems.Num());
	for (int32 DropIdx = 0; DropIdx < InDropItems.Num(); ++DropIdx)
	{
		UBattleItemDefinition* DropItem = InDropItems[DropIdx];
		const int32 Quantity = InDropQuantities.IsValidIndex(DropIdx) ? InDropQuantities[DropIdx] : 1;
		if (DropItem && Quantity > 0)
		{
			FCampaignItemStackDef Stack;
			Stack.Item = DropItem;
			Stack.Quantity = Quantity;
			Entry.GuaranteedDrops.Add(Stack);
		}
	}
	Encounters.Add(MoveTemp(Entry));
}

void UCampaignDefinition::BuildCoreSpecs(
	TArray<FHeroCampaignSpec>& OutHeroSpecs,
	TArray<FBattleItemSpec>& OutCatalog,
	TArray<FBattleInventorySlot>& OutStartingInventory,
	TArray<FEncounterCampaignSpec>& OutEncounters) const
{
	OutHeroSpecs.Reset();
	OutCatalog.Reset();
	OutStartingInventory.Reset();
	OutEncounters.Reset();

	OutHeroSpecs.Reserve(Heroes.Num());
	for (const FHeroCampaignEntry& Entry : Heroes)
	{
		if (!Entry.Hero)
		{
			continue;
		}
		FHeroCampaignSpec Spec;
		Spec.HeroId = EffectiveHeroId(Entry.Hero.Get());
		Spec.BaseStats.MaxHP = Entry.Hero->MaxHP;
		Spec.BaseStats.Attack = Entry.Hero->Attack;
		Spec.BaseStats.Defense = Entry.Hero->Defense;
		Spec.BaseStats.Speed = Entry.Hero->Speed;
		Spec.BaseStats.MaxMP = Entry.Hero->MaxMP;
		Spec.Chains.Reserve(Entry.ChainUnlocks.Num());
		for (const FHeroChainUnlockDef& Unlock : Entry.ChainUnlocks)
		{
			if (!Unlock.ChainStrike)
			{
				continue;
			}
			FChainUnlockEntry CoreUnlock;
			CoreUnlock.ChainId = EffectiveChainId(Unlock.ChainStrike.Get());
			CoreUnlock.UnlockLevel = FMath::Clamp(Unlock.UnlockLevel, 1, BattleRules::MaxHeroLevel);
			Spec.Chains.Add(CoreUnlock);
		}
		Spec.Spells.Reserve(Entry.SpellUnlocks.Num());
		for (const FHeroSpellUnlockDef& SpellUnlock : Entry.SpellUnlocks)
		{
			if (!SpellUnlock.Spell)
			{
				continue;
			}
			FSpellUnlockEntry CoreSpellUnlock;
			CoreSpellUnlock.SpellId = SpellUnlock.Spell->EffectiveId();
			CoreSpellUnlock.UnlockLevel = FMath::Clamp(SpellUnlock.UnlockLevel, 1, BattleRules::MaxHeroLevel);
			Spec.Spells.Add(CoreSpellUnlock);
		}
		OutHeroSpecs.Add(MoveTemp(Spec));
	}

	OutCatalog.Reserve(Items.Num());
	for (const TObjectPtr<UBattleItemDefinition>& Item : Items)
	{
		if (Item)
		{
			OutCatalog.Add(Item->ToCore());
		}
	}

	OutStartingInventory.Reserve(StartingInventory.Num());
	for (const FCampaignItemStackDef& Stack : StartingInventory)
	{
		if (Stack.Item && Stack.Quantity > 0)
		{
			OutStartingInventory.Add(FBattleInventorySlot{ Stack.Item->EffectiveId(), Stack.Quantity });
		}
	}

	OutEncounters.Reserve(Encounters.Num());
	for (const FCampaignEncounterEntry& Entry : Encounters)
	{
		FEncounterCampaignSpec EncSpec;
		EncSpec.EncounterId = !Entry.EncounterId.IsNone()
			? Entry.EncounterId
			: (Entry.Encounter ? Entry.Encounter->GetFName() : NAME_None);
		EncSpec.RecommendedLevel = FMath::Max(1, Entry.RecommendedLevel);
		EncSpec.GuaranteedDrops.Reserve(Entry.GuaranteedDrops.Num());
		for (const FCampaignItemStackDef& Drop : Entry.GuaranteedDrops)
		{
			if (Drop.Item && Drop.Quantity > 0)
			{
				EncSpec.GuaranteedDrops.Add(FEncounterDropSpec{ Drop.Item->EffectiveId(), Drop.Quantity });
			}
		}
		OutEncounters.Add(MoveTemp(EncSpec));
	}
}

const UBattleItemDefinition* UCampaignDefinition::FindItemDefinition(FName InItemId) const
{
	if (InItemId.IsNone())
	{
		return nullptr;
	}
	for (const TObjectPtr<UBattleItemDefinition>& Item : Items)
	{
		if (Item && Item->EffectiveId() == InItemId)
		{
			return Item.Get();
		}
	}
	return nullptr;
}

const UChainStrikeDefinition* UCampaignDefinition::FindChainDefinition(int32 InHeroIndex, FName InChainId) const
{
	if (!Heroes.IsValidIndex(InHeroIndex) || InChainId.IsNone())
	{
		return nullptr;
	}
	const FHeroCampaignEntry& Entry = Heroes[InHeroIndex];
	for (const FHeroChainUnlockDef& Unlock : Entry.ChainUnlocks)
	{
		if (Unlock.ChainStrike && EffectiveChainId(Unlock.ChainStrike.Get()) == InChainId)
		{
			return Unlock.ChainStrike.Get();
		}
	}
	if (Entry.Hero)
	{
		for (const TObjectPtr<UChainStrikeDefinition>& Chain : Entry.Hero->ChainStrikes)
		{
			if (Chain && EffectiveChainId(Chain.Get()) == InChainId)
			{
				return Chain.Get();
			}
		}
	}
	return nullptr;
}

const UBattleSpellDefinition* UCampaignDefinition::FindSpellDefinition(int32 InHeroIndex, FName InSpellId) const
{
	if (!Heroes.IsValidIndex(InHeroIndex) || InSpellId.IsNone())
	{
		return nullptr;
	}
	const FHeroCampaignEntry& Entry = Heroes[InHeroIndex];
	for (const FHeroSpellUnlockDef& Unlock : Entry.SpellUnlocks)
	{
		if (Unlock.Spell && Unlock.Spell->EffectiveId() == InSpellId)
		{
			return Unlock.Spell.Get();
		}
	}
	if (Entry.Hero)
	{
		for (const TObjectPtr<UBattleSpellDefinition>& Spell : Entry.Hero->Spells)
		{
			if (Spell && Spell->EffectiveId() == InSpellId)
			{
				return Spell.Get();
			}
		}
	}
	return nullptr;
}

const UBattleSpellDefinition* UCampaignDefinition::FindAnySpellDefinition(FName InSpellId) const
{
	if (InSpellId.IsNone())
	{
		return nullptr;
	}
	for (int32 HeroIdx = 0; HeroIdx < Heroes.Num(); ++HeroIdx)
	{
		if (const UBattleSpellDefinition* Found = FindSpellDefinition(HeroIdx, InSpellId))
		{
			return Found;
		}
	}
	return nullptr;
}

#if WITH_EDITOR

EDataValidationResult UBattleItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}
	if (Potency <= 0)
	{
		Context.AddError(FText::FromString(TEXT("Potency must be greater than 0")));
		Result = EDataValidationResult::Invalid;
	}
	if (Effect == EBattleConsumableEffect::ReviveAlly && Potency > 100)
	{
		Context.AddError(FText::FromString(TEXT("ReviveAlly Potency must not exceed 100")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}

EDataValidationResult UCampaignDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (Heroes.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("Campaign must define at least one hero")));
		Result = EDataValidationResult::Invalid;
	}
	if (Encounters.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("Campaign must define at least one encounter")));
		Result = EDataValidationResult::Invalid;
	}

	TSet<FName> SeenItemIds;
	for (int32 ItemIdx = 0; ItemIdx < Items.Num(); ++ItemIdx)
	{
		const UBattleItemDefinition* Item = Items[ItemIdx].Get();
		if (!Item)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Items[%d] is null"), ItemIdx)));
			Result = EDataValidationResult::Invalid;
			continue;
		}
		const FName Id = Item->EffectiveId();
		if (SeenItemIds.Contains(Id))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Duplicate item id '%s' in Campaign Items"), *Id.ToString())));
			Result = EDataValidationResult::Invalid;
		}
		else
		{
			SeenItemIds.Add(Id);
		}
	}

	int64 TotalStartingItems = 0;
	for (int32 StackIdx = 0; StackIdx < StartingInventory.Num(); ++StackIdx)
	{
		const FCampaignItemStackDef& Stack = StartingInventory[StackIdx];
		if (!Stack.Item)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingInventory[%d].Item is null"), StackIdx)));
			Result = EDataValidationResult::Invalid;
		}
		else if (!SeenItemIds.Contains(Stack.Item->EffectiveId()))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingInventory[%d] item '%s' is not in Campaign Items"), StackIdx, *Stack.Item->EffectiveId().ToString())));
			Result = EDataValidationResult::Invalid;
		}
		if (Stack.Quantity <= 0)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingInventory[%d].Quantity must be greater than 0"), StackIdx)));
			Result = EDataValidationResult::Invalid;
		}
		else
		{
			TotalStartingItems += Stack.Quantity;
		}
	}
	if (TotalStartingItems > BattleRules::MaxPouchItems)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("StartingInventory total exceeds MaxPouchItems (%d)"), BattleRules::MaxPouchItems)));
		Result = EDataValidationResult::Invalid;
	}

	for (int32 HeroIdx = 0; HeroIdx < Heroes.Num(); ++HeroIdx)
	{
		const FHeroCampaignEntry& Entry = Heroes[HeroIdx];
		if (!Entry.Hero)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].Hero is null"), HeroIdx)));
			Result = EDataValidationResult::Invalid;
		}
		bool bHasLv1Chain = false;
		for (int32 UnlockIdx = 0; UnlockIdx < Entry.ChainUnlocks.Num(); ++UnlockIdx)
		{
			const FHeroChainUnlockDef& Unlock = Entry.ChainUnlocks[UnlockIdx];
			if (!Unlock.ChainStrike)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].ChainUnlocks[%d].ChainStrike is null"), HeroIdx, UnlockIdx)));
				Result = EDataValidationResult::Invalid;
			}
			else if (Unlock.UnlockLevel <= 1)
			{
				bHasLv1Chain = true;
			}
		}
		if (!bHasLv1Chain)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d] must have at least one Chain Strike unlocked at level 1"), HeroIdx)));
			Result = EDataValidationResult::Invalid;
		}
		for (int32 SpellIdx = 0; SpellIdx < Entry.SpellUnlocks.Num(); ++SpellIdx)
		{
			const FHeroSpellUnlockDef& SpellUnlock = Entry.SpellUnlocks[SpellIdx];
			if (!SpellUnlock.Spell)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].SpellUnlocks[%d].Spell is null"), HeroIdx, SpellIdx)));
				Result = EDataValidationResult::Invalid;
			}
		}
	}

	for (int32 EncIdx = 0; EncIdx < Encounters.Num(); ++EncIdx)
	{
		const FCampaignEncounterEntry& Entry = Encounters[EncIdx];
		if (!Entry.Encounter)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Encounters[%d].Encounter is null"), EncIdx)));
			Result = EDataValidationResult::Invalid;
		}
		for (int32 DropIdx = 0; DropIdx < Entry.GuaranteedDrops.Num(); ++DropIdx)
		{
			const FCampaignItemStackDef& Drop = Entry.GuaranteedDrops[DropIdx];
			if (!Drop.Item)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Encounters[%d].GuaranteedDrops[%d].Item is null"), EncIdx, DropIdx)));
				Result = EDataValidationResult::Invalid;
			}
			else if (!SeenItemIds.Contains(Drop.Item->EffectiveId()))
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Encounters[%d].GuaranteedDrops[%d] item '%s' is not in Campaign Items"), EncIdx, DropIdx, *Drop.Item->EffectiveId().ToString())));
				Result = EDataValidationResult::Invalid;
			}
		}
	}

	return Result;
}

#endif
