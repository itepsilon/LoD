#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"

namespace
{
	void PopulateSaveGameFromState(const FCampaignState& InState, UAscendantSaveGame& OutSaveGame)
	{
		OutSaveGame.SaveVersion = UAscendantSaveGame::CurrentSaveVersion;
		OutSaveGame.SavedTimestampUtc = FDateTime::UtcNow().ToIso8601();
		OutSaveGame.ActiveEncounterIndex = InState.ActiveEncounterIndex;
		OutSaveGame.ClearedEncounters = InState.ClearedEncounters.Array();

		OutSaveGame.Party.Reset(InState.Party.Num());
		for (const FHeroProgressState& HeroState : InState.Party)
		{
			FAscendantSavedHeroState& SavedHero = OutSaveGame.Party.AddDefaulted_GetRef();
			SavedHero.HeroId = HeroState.HeroId;
			SavedHero.Level = HeroState.Level;
			SavedHero.XP = HeroState.XP;
			SavedHero.CurrentHP = HeroState.CurrentHP;
			SavedHero.CurrentSpirit = HeroState.CurrentSpirit;
			SavedHero.EquippedChainId = HeroState.EquippedChainId;
			SavedHero.ChainMastery.Reserve(HeroState.ChainCompletions.Num());
			for (const TPair<FName, int32>& Pair : HeroState.ChainCompletions)
			{
				FAscendantSavedChainMastery& Mastery = SavedHero.ChainMastery.AddDefaulted_GetRef();
				Mastery.ChainId = Pair.Key;
				Mastery.Completions = Pair.Value;
			}
		}

		OutSaveGame.Inventory.Reset(InState.Inventory.Num());
		for (const FBattleInventorySlot& Slot : InState.Inventory)
		{
			FAscendantSavedItemSlot& SavedSlot = OutSaveGame.Inventory.AddDefaulted_GetRef();
			SavedSlot.ItemId = Slot.ItemId;
			SavedSlot.Quantity = Slot.Quantity;
		}
	}

	FCampaignState ConvertSaveGameToState(const UAscendantSaveGame& InSaveGame)
	{
		FCampaignState OutState;
		OutState.ActiveEncounterIndex = InSaveGame.ActiveEncounterIndex;
		OutState.ClearedEncounters.Append(InSaveGame.ClearedEncounters);

		OutState.Party.Reserve(InSaveGame.Party.Num());
		for (const FAscendantSavedHeroState& SavedHero : InSaveGame.Party)
		{
			FHeroProgressState& HeroState = OutState.Party.AddDefaulted_GetRef();
			HeroState.HeroId = SavedHero.HeroId;
			HeroState.XP = FMath::Max(0, SavedHero.XP);
			HeroState.Level = FBattleProgression::LevelForXP(HeroState.XP);
			HeroState.CurrentHP = SavedHero.CurrentHP;
			HeroState.CurrentSpirit = SavedHero.CurrentSpirit;
			HeroState.EquippedChainId = SavedHero.EquippedChainId;
			for (const FAscendantSavedChainMastery& Mastery : SavedHero.ChainMastery)
			{
				if (!Mastery.ChainId.IsNone() && Mastery.Completions > 0)
				{
					HeroState.ChainCompletions.Add(Mastery.ChainId, Mastery.Completions);
				}
			}
		}

		OutState.Inventory.Reserve(InSaveGame.Inventory.Num());
		for (const FAscendantSavedItemSlot& SavedSlot : InSaveGame.Inventory)
		{
			OutState.Inventory.Add(FBattleInventorySlot{ SavedSlot.ItemId, SavedSlot.Quantity });
		}
		return OutState;
	}
}

void UAscendantCampaignSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	static const TCHAR* DefaultCampaignPackage = TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum");
	static const TCHAR* DefaultCampaignObject = TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum.DA_Campaign_Sanctum");
	if (FPackageName::DoesPackageExist(DefaultCampaignPackage))
	{
		if (UCampaignDefinition* LoadedDef = LoadObject<UCampaignDefinition>(nullptr, DefaultCampaignObject))
		{
			InitializeWithDefinition(LoadedDef);
		}
	}
}

void UAscendantCampaignSubsystem::InitializeWithDefinition(UCampaignDefinition* InDefinition)
{
	ActiveCampaignDef = InDefinition;
	StartNewCampaign();
}

void UAscendantCampaignSubsystem::StartNewCampaign()
{
	RebuildCoreSpecs();
	if (ActiveCampaignDef)
	{
		State = FBattleProgression::MakeInitialState(HeroSpecs, StartingInventory);
	}
	else
	{
		State = FCampaignState();
	}
}

const UBattleEncounterDefinition* UAscendantCampaignSubsystem::GetActiveEncounterDefinition() const
{
	if (!ActiveCampaignDef || !ActiveCampaignDef->Encounters.IsValidIndex(State.ActiveEncounterIndex))
	{
		return nullptr;
	}
	return ActiveCampaignDef->Encounters[State.ActiveEncounterIndex].Encounter.Get();
}

bool UAscendantCampaignSubsystem::SetActiveEncounterIndex(int32 InEncounterIndex)
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	if (!FBattleProgression::IsEncounterUnlocked(State, EncounterSpecs, InEncounterIndex))
	{
		return false;
	}
	State.ActiveEncounterIndex = InEncounterIndex;
	return true;
}

bool UAscendantCampaignSubsystem::EquipHeroChainStrike(int32 InHeroIndex, FName InChainId)
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	return FBattleProgression::EquipChainStrike(State, HeroSpecs, InHeroIndex, InChainId);
}

bool UAscendantCampaignSubsystem::UseCampItem(int32 InSlotIndex, int32 InTargetHeroIndex)
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	return FBattleProgression::UseCampItem(State, HeroSpecs, ItemCatalog, InSlotIndex, InTargetHeroIndex);
}

void UAscendantCampaignSubsystem::RestAtCamp()
{
	if (ActiveCampaignDef)
	{
		FBattleProgression::RestAtCamp(State, HeroSpecs);
	}
}

bool UAscendantCampaignSubsystem::BuildActiveBattleSetup(
	const FBattleSettings& InSettings,
	FBattleSetup& OutSetup,
	TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (!ActiveCampaignDef)
	{
		OutErrors.Add(TEXT("No active campaign definition"));
		return false;
	}
	const UBattleEncounterDefinition* Encounter = GetActiveEncounterDefinition();
	if (!Encounter)
	{
		OutErrors.Add(TEXT("Active campaign encounter is null or out of range"));
		return false;
	}
	return FBattleSetupBuilder::BuildForCampaign(*Encounter, *ActiveCampaignDef, State, InSettings, OutSetup, OutErrors);
}

void UAscendantCampaignSubsystem::RecordBattleVictory(
	const FBattleSimulation& InFinishedSim,
	int32 InEarnedXP,
	FVictorySummary& OutSummary)
{
	OutSummary = FVictorySummary();
	if (!ActiveCampaignDef)
	{
		return;
	}

	FName ClearedEncounterId = NAME_None;
	TArray<FEncounterDropSpec> Drops;
	if (EncounterSpecs.IsValidIndex(State.ActiveEncounterIndex))
	{
		ClearedEncounterId = EncounterSpecs[State.ActiveEncounterIndex].EncounterId;
		Drops = EncounterSpecs[State.ActiveEncounterIndex].GuaranteedDrops;
	}

	FBattleProgression::ApplyBattleVictory(
		State,
		HeroSpecs,
		InFinishedSim,
		InEarnedXP,
		Drops,
		ClearedEncounterId,
		OutSummary);
}

bool UAscendantCampaignSubsystem::SaveToSlot(int32 InSlotIndex)
{
	if (!IsValidSlotIndex(InSlotIndex) || !ActiveCampaignDef)
	{
		return false;
	}
	UAscendantSaveGame* SaveObj = Cast<UAscendantSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
	if (!SaveObj)
	{
		return false;
	}
	PopulateSaveGameFromState(State, *SaveObj);
	return UGameplayStatics::SaveGameToSlot(SaveObj, MakeSlotName(InSlotIndex), 0);
}

bool UAscendantCampaignSubsystem::LoadFromSlot(int32 InSlotIndex)
{
	if (!IsValidSlotIndex(InSlotIndex) || !ActiveCampaignDef)
	{
		return false;
	}
	const FString SlotName = MakeSlotName(InSlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return false;
	}

	UAscendantSaveGame* Loaded = Cast<UAscendantSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Loaded || Loaded->SaveVersion != UAscendantSaveGame::CurrentSaveVersion)
	{
		return false;
	}

	FCampaignState CandidateState = ConvertSaveGameToState(*Loaded);
	FBattleProgression::SanitizeLoadedState(CandidateState, HeroSpecs, ItemCatalog, EncounterSpecs);
	State = MoveTemp(CandidateState);
	return true;
}

bool UAscendantCampaignSubsystem::DeleteSlot(int32 InSlotIndex)
{
	if (!IsValidSlotIndex(InSlotIndex))
	{
		return false;
	}
	const FString SlotName = MakeSlotName(InSlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return false;
	}
	return UGameplayStatics::DeleteGameInSlot(SlotName, 0);
}

FAscendantSaveSlotSummary UAscendantCampaignSubsystem::GetSlotSummary(int32 InSlotIndex) const
{
	FAscendantSaveSlotSummary Summary;
	if (!IsValidSlotIndex(InSlotIndex))
	{
		return Summary;
	}
	const FString SlotName = MakeSlotName(InSlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return Summary;
	}

	UAscendantSaveGame* Loaded = Cast<UAscendantSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Loaded || Loaded->SaveVersion != UAscendantSaveGame::CurrentSaveVersion)
	{
		return Summary;
	}

	FCampaignState CandidateState = ConvertSaveGameToState(*Loaded);
	if (ActiveCampaignDef)
	{
		FBattleProgression::SanitizeLoadedState(CandidateState, HeroSpecs, ItemCatalog, EncounterSpecs);
		if (ActiveCampaignDef->Encounters.IsValidIndex(CandidateState.ActiveEncounterIndex))
		{
			Summary.ActiveEncounterName = ActiveCampaignDef->Encounters[CandidateState.ActiveEncounterIndex].DisplayName;
		}
	}

	Summary.bOccupied = true;
	Summary.SavedTimestampUtc = Loaded->SavedTimestampUtc;
	Summary.LeadHeroLevel = CandidateState.Party.Num() > 0 ? CandidateState.Party[0].Level : 1;
	Summary.ClearedEncounterCount = CandidateState.ClearedEncounters.Num();
	Summary.PouchItemCount = FBattleProgression::TotalPouchCount(CandidateState.Inventory);
	return Summary;
}

void UAscendantCampaignSubsystem::RebuildCoreSpecs()
{
	if (ActiveCampaignDef)
	{
		ActiveCampaignDef->BuildCoreSpecs(HeroSpecs, ItemCatalog, StartingInventory, EncounterSpecs);
	}
	else
	{
		HeroSpecs.Reset();
		ItemCatalog.Reset();
		StartingInventory.Reset();
		EncounterSpecs.Reset();
	}
}

bool UAscendantCampaignSubsystem::IsValidSlotIndex(int32 InSlotIndex) const
{
	return InSlotIndex >= 0 && InSlotIndex < NumSaveSlots;
}

FString UAscendantCampaignSubsystem::MakeSlotName(int32 InSlotIndex) const
{
	return FString::Printf(TEXT("%s%d"), *SlotPrefix, InSlotIndex);
}
