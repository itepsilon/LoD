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

FBattleGearSpec UBattleGearDefinition::ToCore() const
{
	FBattleGearSpec Spec;
	Spec.Id = EffectiveId();
	Spec.Slot = BattleGearSlotToCore(Slot);
	Spec.RestrictedHeroId = RestrictedHeroId;
	Spec.StatBonus.MaxHP = BonusMaxHP;
	Spec.StatBonus.Attack = BonusAttack;
	Spec.StatBonus.Defense = BonusDefense;
	Spec.StatBonus.Speed = BonusSpeed;
	Spec.StatBonus.MaxMP = BonusMaxMP;
	Spec.WardElement = BattleElementToCore(WardElement);
	Spec.ImmuneStatus = BattleStatusToCore(ImmuneStatus);
	Spec.SpiritGainBonus = SpiritGainBonus;
	Spec.SpellPowerBonus = SpellPowerBonus;
	return Spec;
}

void UCampaignDefinition::ClearAll()
{
	Heroes.Reset();
	Items.Reset();
	StartingInventory.Reset();
	Encounters.Reset();
	GearCatalog.Reset();
	StartingArmory.Reset();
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

void UCampaignDefinition::AddGear(UBattleGearDefinition* InGear)
{
	if (InGear)
	{
		GearCatalog.AddUnique(InGear);
	}
}

void UCampaignDefinition::AddStartingGear(UBattleGearDefinition* InGear, int32 InQuantity)
{
	if (InGear && InQuantity > 0)
	{
		FCampaignGearStackDef Stack;
		Stack.Gear = InGear;
		Stack.Quantity = InQuantity;
		StartingArmory.Add(Stack);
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

void UCampaignDefinition::SetHeroStarterGear(
	int32 InHeroIndex,
	UBattleGearDefinition* InWeapon,
	UBattleGearDefinition* InArmor,
	UBattleGearDefinition* InRelic)
{
	if (!Heroes.IsValidIndex(InHeroIndex))
	{
		return;
	}
	FHeroCampaignEntry& Entry = Heroes[InHeroIndex];
	Entry.StarterWeapon = InWeapon;
	Entry.StarterArmor = InArmor;
	Entry.StarterRelic = InRelic;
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

void UCampaignDefinition::SetEncounterFirstClearGear(
	int32 InEncounterIndex,
	const TArray<UBattleGearDefinition*>& InGearDrops)
{
	if (!Encounters.IsValidIndex(InEncounterIndex))
	{
		return;
	}
	FCampaignEncounterEntry& Entry = Encounters[InEncounterIndex];
	Entry.FirstClearGearDrops.Reset();
	Entry.FirstClearGearDrops.Reserve(InGearDrops.Num());
	for (UBattleGearDefinition* GearDef : InGearDrops)
	{
		if (GearDef)
		{
			Entry.FirstClearGearDrops.Add(GearDef);
		}
	}
}

void UCampaignDefinition::BuildCoreSpecs(
	TArray<FHeroCampaignSpec>& OutHeroSpecs,
	TArray<FBattleItemSpec>& OutCatalog,
	TArray<FBattleInventorySlot>& OutStartingInventory,
	TArray<FEncounterCampaignSpec>& OutEncounters) const
{
	TArray<FBattleGearSpec> UnusedGearCatalog;
	TArray<FBattleArmorySlot> UnusedStartingArmory;
	BuildCoreSpecs(
		OutHeroSpecs,
		OutCatalog,
		OutStartingInventory,
		OutEncounters,
		UnusedGearCatalog,
		UnusedStartingArmory);
}

void UCampaignDefinition::BuildCoreSpecs(
	TArray<FHeroCampaignSpec>& OutHeroSpecs,
	TArray<FBattleItemSpec>& OutCatalog,
	TArray<FBattleInventorySlot>& OutStartingInventory,
	TArray<FEncounterCampaignSpec>& OutEncounters,
	TArray<FBattleGearSpec>& OutGearCatalog,
	TArray<FBattleArmorySlot>& OutStartingArmory) const
{
	OutHeroSpecs.Reset();
	OutCatalog.Reset();
	OutStartingInventory.Reset();
	OutEncounters.Reset();
	OutGearCatalog.Reset();
	OutStartingArmory.Reset();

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
		Spec.StarterGear.WeaponId = Entry.StarterWeapon ? Entry.StarterWeapon->EffectiveId() : NAME_None;
		Spec.StarterGear.ArmorId = Entry.StarterArmor ? Entry.StarterArmor->EffectiveId() : NAME_None;
		Spec.StarterGear.RelicId = Entry.StarterRelic ? Entry.StarterRelic->EffectiveId() : NAME_None;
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
		EncSpec.FirstClearGearDrops.Reserve(Entry.FirstClearGearDrops.Num());
		for (const TObjectPtr<UBattleGearDefinition>& GearDrop : Entry.FirstClearGearDrops)
		{
			if (GearDrop)
			{
				EncSpec.FirstClearGearDrops.Add(GearDrop->EffectiveId());
			}
		}
		OutEncounters.Add(MoveTemp(EncSpec));
	}

	OutGearCatalog.Reserve(GearCatalog.Num());
	for (const TObjectPtr<UBattleGearDefinition>& Gear : GearCatalog)
	{
		if (Gear)
		{
			OutGearCatalog.Add(Gear->ToCore());
		}
	}

	OutStartingArmory.Reserve(StartingArmory.Num());
	for (const FCampaignGearStackDef& Stack : StartingArmory)
	{
		if (Stack.Gear && Stack.Quantity > 0)
		{
			OutStartingArmory.Add(FBattleArmorySlot{ Stack.Gear->EffectiveId(), Stack.Quantity });
		}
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

const UBattleGearDefinition* UCampaignDefinition::FindGearDefinition(FName InGearId) const
{
	if (InGearId.IsNone())
	{
		return nullptr;
	}
	for (const TObjectPtr<UBattleGearDefinition>& Gear : GearCatalog)
	{
		if (Gear && Gear->EffectiveId() == InGearId)
		{
			return Gear.Get();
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

EDataValidationResult UBattleGearDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("Gear DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}
	if (BonusMaxHP < 0)
	{
		Context.AddError(FText::FromString(TEXT("Gear BonusMaxHP must be non-negative")));
		Result = EDataValidationResult::Invalid;
	}
	if (BonusMaxMP < 0)
	{
		Context.AddError(FText::FromString(TEXT("Gear BonusMaxMP must be non-negative")));
		Result = EDataValidationResult::Invalid;
	}
	if (!FMath::IsFinite(SpiritGainBonus) || SpiritGainBonus < 0.0f)
	{
		Context.AddError(FText::FromString(TEXT("Gear SpiritGainBonus must be finite and non-negative")));
		Result = EDataValidationResult::Invalid;
	}
	if (!FMath::IsFinite(SpellPowerBonus) || SpellPowerBonus < 0.0f)
	{
		Context.AddError(FText::FromString(TEXT("Gear SpellPowerBonus must be finite and non-negative")));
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

	TSet<FName> SeenGearIds;
	for (int32 GearIdx = 0; GearIdx < GearCatalog.Num(); ++GearIdx)
	{
		const UBattleGearDefinition* Gear = GearCatalog[GearIdx].Get();
		if (!Gear)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("GearCatalog[%d] is null"), GearIdx)));
			Result = EDataValidationResult::Invalid;
			continue;
		}
		const FName GearKey = Gear->EffectiveId();
		if (SeenGearIds.Contains(GearKey))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Duplicate gear id '%s' in Campaign GearCatalog"), *GearKey.ToString())));
			Result = EDataValidationResult::Invalid;
		}
		else
		{
			SeenGearIds.Add(GearKey);
		}
	}

	for (int32 StackIdx = 0; StackIdx < StartingArmory.Num(); ++StackIdx)
	{
		const FCampaignGearStackDef& Stack = StartingArmory[StackIdx];
		if (!Stack.Gear)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingArmory[%d].Gear is null"), StackIdx)));
			Result = EDataValidationResult::Invalid;
		}
		else if (!SeenGearIds.Contains(Stack.Gear->EffectiveId()))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingArmory[%d] gear '%s' is not in Campaign GearCatalog"), StackIdx, *Stack.Gear->EffectiveId().ToString())));
			Result = EDataValidationResult::Invalid;
		}
		if (Stack.Quantity <= 0)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("StartingArmory[%d].Quantity must be greater than 0"), StackIdx)));
			Result = EDataValidationResult::Invalid;
		}
	}

	auto ValidateStarterGear = [&](int32 InHeroIdx, const UBattleGearDefinition* InGearDef, EBattleGearSlotType InExpectedSlot, const TCHAR* InSlotLabel, FName InHeroId)
	{
		if (!InGearDef)
		{
			return;
		}
		if (!SeenGearIds.Contains(InGearDef->EffectiveId()))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].%s '%s' is not in Campaign GearCatalog"), InHeroIdx, InSlotLabel, *InGearDef->EffectiveId().ToString())));
			Result = EDataValidationResult::Invalid;
		}
		if (InGearDef->Slot != InExpectedSlot)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].%s '%s' has mismatched gear slot"), InHeroIdx, InSlotLabel, *InGearDef->EffectiveId().ToString())));
			Result = EDataValidationResult::Invalid;
		}
		if (!InGearDef->RestrictedHeroId.IsNone() && !InHeroId.IsNone() && InGearDef->RestrictedHeroId != InHeroId)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].%s '%s' is restricted to hero '%s'"), InHeroIdx, InSlotLabel, *InGearDef->EffectiveId().ToString(), *InGearDef->RestrictedHeroId.ToString())));
			Result = EDataValidationResult::Invalid;
		}
	};

	for (int32 HeroIdx = 0; HeroIdx < Heroes.Num(); ++HeroIdx)
	{
		const FHeroCampaignEntry& Entry = Heroes[HeroIdx];
		if (!Entry.Hero)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Heroes[%d].Hero is null"), HeroIdx)));
			Result = EDataValidationResult::Invalid;
		}
		const FName HeroEffectiveId = EffectiveHeroId(Entry.Hero.Get());
		ValidateStarterGear(HeroIdx, Entry.StarterWeapon.Get(), EBattleGearSlotType::Weapon, TEXT("StarterWeapon"), HeroEffectiveId);
		ValidateStarterGear(HeroIdx, Entry.StarterArmor.Get(), EBattleGearSlotType::Armor, TEXT("StarterArmor"), HeroEffectiveId);
		ValidateStarterGear(HeroIdx, Entry.StarterRelic.Get(), EBattleGearSlotType::Relic, TEXT("StarterRelic"), HeroEffectiveId);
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
		for (int32 GearDropIdx = 0; GearDropIdx < Entry.FirstClearGearDrops.Num(); ++GearDropIdx)
		{
			const UBattleGearDefinition* GearDrop = Entry.FirstClearGearDrops[GearDropIdx].Get();
			if (!GearDrop)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Encounters[%d].FirstClearGearDrops[%d] is null"), EncIdx, GearDropIdx)));
				Result = EDataValidationResult::Invalid;
			}
			else if (!SeenGearIds.Contains(GearDrop->EffectiveId()))
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("Encounters[%d].FirstClearGearDrops[%d] gear '%s' is not in Campaign GearCatalog"), EncIdx, GearDropIdx, *GearDrop->EffectiveId().ToString())));
				Result = EDataValidationResult::Invalid;
			}
		}
	}

	return Result;
}

#endif
