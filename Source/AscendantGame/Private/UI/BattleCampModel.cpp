#include "UI/BattleCampModel.h"

namespace
{
	const FBattleItemSpec* FindCatalogSpec(const TArray<FBattleItemSpec>& InCatalog, FName InItemId)
	{
		return InCatalog.FindByPredicate([InItemId](const FBattleItemSpec& Spec)
		{
			return Spec.Id == InItemId;
		});
	}
}

TArray<FName> FBattleCampModel::BuildArmorySubOptions(
	int32 InRowIndex,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	TArray<FName> Options;
	if (InRowIndex < 0)
	{
		return Options;
	}
	const int32 HeroIdx = InRowIndex / 3;
	const EBattleGearSlot Slot = static_cast<EBattleGearSlot>(InRowIndex % 3);
	if (!InState.Party.IsValidIndex(HeroIdx) || !InHeroes.IsValidIndex(HeroIdx))
	{
		return Options;
	}

	if (Slot == EBattleGearSlot::Relic)
	{
		Options.Add(NAME_None);
	}

	const FName HeroId = InHeroes[HeroIdx].HeroId;
	for (const FBattleGearSpec& Spec : InGearCatalog)
	{
		if (Spec.Id.IsNone() || Spec.Slot != Slot)
		{
			continue;
		}
		if (!Spec.RestrictedHeroId.IsNone() && Spec.RestrictedHeroId != HeroId)
		{
			continue;
		}
		if (FBattleProgression::GetOwnedGearCount(InState.Armory, Spec.Id) <= 0)
		{
			continue;
		}
		if (!Options.Contains(Spec.Id))
		{
			Options.Add(Spec.Id);
		}
	}
	return Options;
}

void FBattleCampModel::Open(EBattleCampTab InInitialTab)
{
	ActiveTab = InInitialTab;
	SelectedRow = 0;
	SelectedSubIndex = 0;
	StatusMessage = FText::GetEmpty();
}

void FBattleCampModel::SwitchTab(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}
	const int32 Current = static_cast<int32>(ActiveTab);
	const int32 Wrapped = ((Current + (Delta % NumTabs)) + NumTabs) % NumTabs;
	ActiveTab = static_cast<EBattleCampTab>(Wrapped);
	SelectedRow = 0;
	SelectedSubIndex = 0;
}

void FBattleCampModel::SetTab(EBattleCampTab InTab)
{
	if (ActiveTab == InTab)
	{
		return;
	}
	ActiveTab = InTab;
	SelectedRow = 0;
	SelectedSubIndex = 0;
}

int32 FBattleCampModel::GetRowCount(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FEncounterCampaignSpec>& InEncounters) const
{
	switch (ActiveTab)
	{
	case EBattleCampTab::PartyChains:
		return FMath::Min(InState.Party.Num(), InHeroes.Num());
	case EBattleCampTab::Armory:
		return FMath::Min(InState.Party.Num(), InHeroes.Num()) * 3;
	case EBattleCampTab::PouchRest:
		return 1 + InState.Inventory.Num();
	case EBattleCampTab::Encounters:
		return InEncounters.Num();
	case EBattleCampTab::SaveLoad:
		return NumSaveSlots + 1;
	}
	return 0;
}

int32 FBattleCampModel::GetSubOptionCount(
	int32 RowIndex,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FBattleGearSpec>& InGearCatalog) const
{
	switch (ActiveTab)
	{
	case EBattleCampTab::PartyChains:
		return InHeroes.IsValidIndex(RowIndex) ? InHeroes[RowIndex].Chains.Num() : 0;
	case EBattleCampTab::Armory:
		return BuildArmorySubOptions(RowIndex, InState, InHeroes, InGearCatalog).Num();
	case EBattleCampTab::PouchRest:
	{
		if (RowIndex <= 0)
		{
			return 0;
		}
		const int32 SlotIndex = RowIndex - 1;
		if (!InState.Inventory.IsValidIndex(SlotIndex))
		{
			return 0;
		}
		const FBattleItemSpec* Spec = FindCatalogSpec(InCatalog, InState.Inventory[SlotIndex].ItemId);
		if (Spec && (Spec->Effect == EBattleItemEffect::HealHP || Spec->Effect == EBattleItemEffect::RestoreMP))
		{
			return FMath::Min(InState.Party.Num(), InHeroes.Num());
		}
		return 0;
	}
	case EBattleCampTab::Encounters:
		return 0;
	case EBattleCampTab::SaveLoad:
		return (RowIndex >= 0 && RowIndex < NumSaveSlots) ? 2 : 0;
	}
	return 0;
}

void FBattleCampModel::MoveRow(
	int32 Delta,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	(void)InCatalog;
	(void)InGearCatalog;
	const int32 RowCount = GetRowCount(InState, InHeroes, InEncounters);
	if (RowCount <= 0 || Delta == 0)
	{
		return;
	}

	const int32 Current = FMath::Clamp(SelectedRow, 0, RowCount - 1);
	const int32 WrappedDelta = ((Delta % RowCount) + RowCount) % RowCount;
	const int32 NewRow = (Current + WrappedDelta) % RowCount;
	if (NewRow != SelectedRow)
	{
		SelectedRow = NewRow;
		SelectedSubIndex = 0;
	}
}

void FBattleCampModel::SelectRow(
	int32 InRowIndex,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	const int32 RowCount = GetRowCount(InState, InHeroes, InEncounters);
	if (InRowIndex < 0 || InRowIndex >= RowCount)
	{
		return;
	}
	if (InRowIndex != SelectedRow)
	{
		SelectedRow = InRowIndex;
		SelectedSubIndex = 0;
	}
	else
	{
		ClampSelection(InState, InHeroes, InCatalog, InEncounters, InGearCatalog);
	}
}

void FBattleCampModel::MoveSubOption(
	int32 Delta,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	(void)InEncounters;
	const int32 SubCount = GetSubOptionCount(SelectedRow, InState, InHeroes, InCatalog, InGearCatalog);
	if (SubCount <= 0 || Delta == 0)
	{
		return;
	}

	const int32 Current = FMath::Clamp(SelectedSubIndex, 0, SubCount - 1);
	const int32 WrappedDelta = ((Delta % SubCount) + SubCount) % SubCount;
	SelectedSubIndex = (Current + WrappedDelta) % SubCount;
}

void FBattleCampModel::SelectSubOption(
	int32 InSubIndex,
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	const int32 SubCount = GetSubOptionCount(SelectedRow, InState, InHeroes, InCatalog, InGearCatalog);
	if (InSubIndex >= 0 && InSubIndex < SubCount)
	{
		SelectedSubIndex = InSubIndex;
	}
}

void FBattleCampModel::ClampSelection(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	const int32 RowCount = GetRowCount(InState, InHeroes, InEncounters);
	SelectedRow = (RowCount > 0) ? FMath::Clamp(SelectedRow, 0, RowCount - 1) : 0;

	const int32 SubCount = GetSubOptionCount(SelectedRow, InState, InHeroes, InCatalog, InGearCatalog);
	SelectedSubIndex = (SubCount > 0) ? FMath::Clamp(SelectedSubIndex, 0, SubCount - 1) : 0;
}

FBattleCampAction FBattleCampModel::Confirm(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	const TArray<FBattleGearSpec>& InGearCatalog) const
{
	FBattleCampAction OutAction;

	switch (ActiveTab)
	{
	case EBattleCampTab::PartyChains:
	{
		if (!InState.Party.IsValidIndex(SelectedRow) || !InHeroes.IsValidIndex(SelectedRow))
		{
			return OutAction;
		}
		const FHeroCampaignSpec& HeroSpec = InHeroes[SelectedRow];
		const FHeroProgressState& HeroState = InState.Party[SelectedRow];
		if (!HeroSpec.Chains.IsValidIndex(SelectedSubIndex))
		{
			return OutAction;
		}
		const FName ChainId = HeroSpec.Chains[SelectedSubIndex].ChainId;
		if (!FBattleProgression::IsChainUnlocked(HeroSpec, HeroState, ChainId))
		{
			return OutAction;
		}
		OutAction.Type = EBattleCampActionType::EquipChain;
		OutAction.PrimaryIndex = SelectedRow;
		OutAction.SecondaryIndex = SelectedSubIndex;
		OutAction.TargetId = ChainId;
		return OutAction;
	}

	case EBattleCampTab::Armory:
	{
		if (SelectedRow < 0)
		{
			return OutAction;
		}
		const int32 HeroIdx = SelectedRow / 3;
		const EBattleGearSlot Slot = static_cast<EBattleGearSlot>(SelectedRow % 3);
		if (!InState.Party.IsValidIndex(HeroIdx) || !InHeroes.IsValidIndex(HeroIdx))
		{
			return OutAction;
		}
		const TArray<FName> Options = BuildArmorySubOptions(SelectedRow, InState, InHeroes, InGearCatalog);
		if (!Options.IsValidIndex(SelectedSubIndex))
		{
			return OutAction;
		}
		const FName CandidateId = Options[SelectedSubIndex];
		if (CandidateId.IsNone() && InState.Party[HeroIdx].EquippedGear.RelicId.IsNone())
		{
			return OutAction;
		}
		if (!FBattleProgression::CanEquipGear(InState, InHeroes, InGearCatalog, HeroIdx, Slot, CandidateId))
		{
			return OutAction;
		}
		OutAction.Type = EBattleCampActionType::EquipGear;
		OutAction.PrimaryIndex = HeroIdx;
		OutAction.SecondaryIndex = static_cast<int32>(Slot);
		OutAction.TargetId = CandidateId;
		return OutAction;
	}

	case EBattleCampTab::PouchRest:
	{
		if (SelectedRow == 0)
		{
			OutAction.Type = EBattleCampActionType::RestAtCamp;
			OutAction.PrimaryIndex = 0;
			return OutAction;
		}

		const int32 SlotIndex = SelectedRow - 1;
		if (!InState.Inventory.IsValidIndex(SlotIndex))
		{
			return OutAction;
		}

		const FName ItemId = InState.Inventory[SlotIndex].ItemId;
		const FBattleItemSpec* Spec = FindCatalogSpec(InCatalog, ItemId);
		if (!Spec)
		{
			return OutAction;
		}

		int32 TargetHeroIndex = INDEX_NONE;
		if (Spec->Effect == EBattleItemEffect::HealHP || Spec->Effect == EBattleItemEffect::RestoreMP)
		{
			if (!InState.Party.IsValidIndex(SelectedSubIndex))
			{
				return OutAction;
			}
			TargetHeroIndex = SelectedSubIndex;
		}

		if (!FBattleProgression::CanUseCampItem(InState, InHeroes, InCatalog, SlotIndex, TargetHeroIndex, InGearCatalog))
		{
			return OutAction;
		}

		OutAction.Type = EBattleCampActionType::UseCampItem;
		OutAction.PrimaryIndex = SlotIndex;
		OutAction.SecondaryIndex = TargetHeroIndex;
		OutAction.TargetId = ItemId;
		return OutAction;
	}

	case EBattleCampTab::Encounters:
	{
		if (!InEncounters.IsValidIndex(SelectedRow)
			|| !FBattleProgression::IsEncounterUnlocked(InState, InEncounters, SelectedRow))
		{
			return OutAction;
		}
		OutAction.Type = EBattleCampActionType::LaunchEncounter;
		OutAction.PrimaryIndex = SelectedRow;
		OutAction.TargetId = InEncounters[SelectedRow].EncounterId;
		return OutAction;
	}

	case EBattleCampTab::SaveLoad:
	{
		if (SelectedRow >= 0 && SelectedRow < NumSaveSlots)
		{
			const int32 Sub = FMath::Clamp(SelectedSubIndex, 0, 1);
			OutAction.Type = (Sub == 0) ? EBattleCampActionType::SaveSlot : EBattleCampActionType::LoadSlot;
			OutAction.PrimaryIndex = SelectedRow;
			OutAction.SecondaryIndex = Sub;
			return OutAction;
		}
		if (SelectedRow == NumSaveSlots)
		{
			OutAction.Type = EBattleCampActionType::StartNewCampaign;
			OutAction.PrimaryIndex = SelectedRow;
			return OutAction;
		}
		return OutAction;
	}
	}

	return OutAction;
}

FBattleCampAction FBattleCampModel::Back() const
{
	FBattleCampAction Action;
	Action.Type = EBattleCampActionType::CloseCamp;
	return Action;
}
