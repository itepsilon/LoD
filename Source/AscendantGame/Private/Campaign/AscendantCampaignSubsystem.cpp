#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldThreatModel.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"

namespace
{
	float SanitizeThreatMeter(float InThreat)
	{
		return FMath::IsFinite(InThreat) ? FMath::Clamp(InThreat, 0.0f, 0.99f) : 0.0f;
	}

	float SanitizeYaw(float InYaw)
	{
		return FMath::IsFinite(InYaw) ? FRotator::NormalizeAxis(InYaw) : 0.0f;
	}

	void PopulateSaveGameFromState(
		const FCampaignState& InState,
		const FFieldWorldState& InFieldState,
		UAscendantSaveGame& OutSaveGame)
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
			SavedHero.CurrentMP = HeroState.CurrentMP;
			SavedHero.CurrentSpirit = HeroState.CurrentSpirit;
			SavedHero.EquippedChainId = HeroState.EquippedChainId;
			SavedHero.EquippedWeaponId = HeroState.EquippedGear.WeaponId;
			SavedHero.EquippedArmorId = HeroState.EquippedGear.ArmorId;
			SavedHero.EquippedRelicId = HeroState.EquippedGear.RelicId;
			SavedHero.ChainMastery.Reserve(HeroState.ChainCompletions.Num());
			for (const TPair<FName, int32>& Pair : HeroState.ChainCompletions)
			{
				FAscendantSavedChainMastery& Mastery = SavedHero.ChainMastery.AddDefaulted_GetRef();
				Mastery.ChainId = Pair.Key;
				Mastery.Completions = Pair.Value;
			}
		}

		OutSaveGame.Inventory.Reset(InState.Inventory.Num());
		for (const FBattleInventorySlot& InvSlot : InState.Inventory)
		{
			FAscendantSavedItemSlot& SavedSlot = OutSaveGame.Inventory.AddDefaulted_GetRef();
			SavedSlot.ItemId = InvSlot.ItemId;
			SavedSlot.Quantity = InvSlot.Quantity;
		}

		OutSaveGame.Armory.Reset(InState.Armory.Num());
		for (const FBattleArmorySlot& GearSlot : InState.Armory)
		{
			FAscendantSavedGearSlot& SavedGear = OutSaveGame.Armory.AddDefaulted_GetRef();
			SavedGear.GearId = GearSlot.GearId;
			SavedGear.Quantity = GearSlot.Quantity;
		}

		const bool bValidTransform = InFieldState.bHasSavedFieldTransform
			&& FFieldSanctumLayout::IsLocationWithinPlayableBounds(InFieldState.PlayerLocation);
		OutSaveGame.bHasSavedFieldTransform = bValidTransform;
		OutSaveGame.FieldPlayerLocation = bValidTransform ? InFieldState.PlayerLocation : FVector::ZeroVector;
		OutSaveGame.FieldPlayerYaw = bValidTransform ? SanitizeYaw(InFieldState.PlayerYaw) : 0.0f;
		OutSaveGame.OpenedReliquaries = InFieldState.OpenedReliquaries.Array();
		OutSaveGame.DefeatedGuardians = InFieldState.DefeatedGuardians.Array();
		OutSaveGame.FieldThreatMeter = SanitizeThreatMeter(InFieldState.ThreatMeter);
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
			HeroState.CurrentMP = (InSaveGame.SaveVersion < 3) ? -1 : SavedHero.CurrentMP;
			HeroState.CurrentSpirit = SavedHero.CurrentSpirit;
			HeroState.EquippedChainId = SavedHero.EquippedChainId;
			if (InSaveGame.SaveVersion >= 4)
			{
				HeroState.EquippedGear.WeaponId = SavedHero.EquippedWeaponId;
				HeroState.EquippedGear.ArmorId = SavedHero.EquippedArmorId;
				HeroState.EquippedGear.RelicId = SavedHero.EquippedRelicId;
			}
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

		if (InSaveGame.SaveVersion >= 4)
		{
			OutState.Armory.Reserve(InSaveGame.Armory.Num());
			for (const FAscendantSavedGearSlot& SavedGear : InSaveGame.Armory)
			{
				OutState.Armory.Add(FBattleArmorySlot{ SavedGear.GearId, SavedGear.Quantity });
			}
		}
		return OutState;
	}

	FFieldWorldState ConvertSaveGameToFieldState(
		const UAscendantSaveGame& InSaveGame,
		const FCampaignState& InSanitizedState)
	{
		FFieldWorldState OutFieldState;
		if (InSaveGame.SaveVersion == 1)
		{
			OutFieldState.bHasSavedFieldTransform = false;
			OutFieldState.ThreatMeter = 0.0f;
			for (const FName& EncounterId : InSanitizedState.ClearedEncounters)
			{
				const FName GuardianId = FFieldSanctumLayout::FindGuardianIdForEncounterId(EncounterId);
				if (!GuardianId.IsNone())
				{
					OutFieldState.DefeatedGuardians.Add(GuardianId);
				}
			}
			return OutFieldState;
		}

		if (InSaveGame.bHasSavedFieldTransform
			&& FFieldSanctumLayout::IsLocationWithinPlayableBounds(InSaveGame.FieldPlayerLocation))
		{
			OutFieldState.bHasSavedFieldTransform = true;
			OutFieldState.PlayerLocation = InSaveGame.FieldPlayerLocation;
			OutFieldState.PlayerYaw = SanitizeYaw(InSaveGame.FieldPlayerYaw);
		}
		for (const FName& ReliquaryId : InSaveGame.OpenedReliquaries)
		{
			if (!ReliquaryId.IsNone())
			{
				OutFieldState.OpenedReliquaries.Add(ReliquaryId);
			}
		}
		for (const FName& GuardianId : InSaveGame.DefeatedGuardians)
		{
			if (!GuardianId.IsNone())
			{
				OutFieldState.DefeatedGuardians.Add(GuardianId);
			}
		}
		OutFieldState.ThreatMeter = SanitizeThreatMeter(InSaveGame.FieldThreatMeter);
		return OutFieldState;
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
		State = FBattleProgression::MakeInitialState(HeroSpecs, StartingInventory, GearCatalog, StartingArmory);
	}
	else
	{
		State = FCampaignState();
	}
	FieldState = FFieldWorldState();
	FieldReturnContext = FFieldReturnContext();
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

bool UAscendantCampaignSubsystem::EquipHeroGear(int32 InHeroIndex, EBattleGearSlot InSlot, FName InGearId)
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	return FBattleProgression::EquipGear(State, HeroSpecs, GearCatalog, InHeroIndex, InSlot, InGearId);
}

bool UAscendantCampaignSubsystem::UseCampItem(int32 InSlotIndex, int32 InTargetHeroIndex)
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	return FBattleProgression::UseCampItem(State, HeroSpecs, ItemCatalog, InSlotIndex, InTargetHeroIndex, GearCatalog);
}

void UAscendantCampaignSubsystem::RestAtCamp()
{
	if (ActiveCampaignDef)
	{
		FBattleProgression::RestAtCamp(State, HeroSpecs, GearCatalog);
		FieldState.ThreatMeter = 0.0f;
	}
}

void UAscendantCampaignSubsystem::UpdateFieldTransformAndThreat(const FVector& InLocation, float InYaw, float InThreatMeter)
{
	if (FFieldSanctumLayout::IsLocationWithinPlayableBounds(InLocation))
	{
		FieldState.bHasSavedFieldTransform = true;
		FieldState.PlayerLocation = InLocation;
		FieldState.PlayerYaw = SanitizeYaw(InYaw);
	}
	FieldState.ThreatMeter = SanitizeThreatMeter(InThreatMeter);
}

bool UAscendantCampaignSubsystem::HasOpenedReliquary(FName InReliquaryId) const
{
	return !InReliquaryId.IsNone() && FieldState.OpenedReliquaries.Contains(InReliquaryId);
}

bool UAscendantCampaignSubsystem::GrantFieldReliquaryLoot(
	FName InReliquaryId,
	const TArray<FBattleInventorySlot>& InItems,
	int32& OutNeededSlots,
	const TArray<FName>& InGearIds)
{
	OutNeededSlots = 0;
	if (!ActiveCampaignDef || InReliquaryId.IsNone() || HasOpenedReliquary(InReliquaryId))
	{
		return false;
	}

	auto IsCatalogItem = [this](FName InItemId) -> bool
	{
		for (const FBattleItemSpec& Spec : ItemCatalog)
		{
			if (Spec.Id == InItemId)
			{
				return true;
			}
		}
		return false;
	};

	auto IsCatalogGear = [this](FName InGearId) -> bool
	{
		for (const FBattleGearSpec& Spec : GearCatalog)
		{
			if (Spec.Id == InGearId)
			{
				return true;
			}
		}
		return false;
	};

	TArray<FBattleInventorySlot> ValidItems;
	int64 TotalIncoming = 0;
	for (const FBattleInventorySlot& ItemSlot : InItems)
	{
		if (!ItemSlot.ItemId.IsNone() && ItemSlot.Quantity > 0 && IsCatalogItem(ItemSlot.ItemId))
		{
			ValidItems.Add(ItemSlot);
			TotalIncoming += ItemSlot.Quantity;
		}
	}

	TArray<FName> ValidGearIds;
	for (const FName GearId : InGearIds)
	{
		if (!GearId.IsNone() && IsCatalogGear(GearId))
		{
			ValidGearIds.Add(GearId);
		}
	}

	if (TotalIncoming <= 0 && ValidGearIds.IsEmpty())
	{
		return false;
	}

	const int64 CurrentCount = FBattleProgression::TotalPouchCount(State.Inventory);
	if (TotalIncoming > 0 && CurrentCount + TotalIncoming > BattleRules::MaxPouchItems)
	{
		OutNeededSlots = static_cast<int32>(FMath::Min<int64>(TotalIncoming, TNumericLimits<int32>::Max()));
		return false;
	}

	for (const FBattleInventorySlot& ItemSlot : ValidItems)
	{
		FBattleProgression::AddItemsToPouch(State.Inventory, ItemSlot.ItemId, ItemSlot.Quantity);
	}
	for (const FName GearId : ValidGearIds)
	{
		FBattleProgression::AddGearToArmory(State.Armory, GearId, 1);
	}
	FieldState.OpenedReliquaries.Add(InReliquaryId);
	return true;
}

bool UAscendantCampaignSubsystem::IsGuardianDefeated(FName InGuardianId) const
{
	return !InGuardianId.IsNone() && FieldState.DefeatedGuardians.Contains(InGuardianId);
}

bool UAscendantCampaignSubsystem::IsEncounterIndexUnlocked(int32 InEncounterIndex) const
{
	if (!ActiveCampaignDef)
	{
		return false;
	}
	return FBattleProgression::IsEncounterUnlocked(State, EncounterSpecs, InEncounterIndex);
}

bool UAscendantCampaignSubsystem::IsCampaignCleared() const
{
	return ActiveCampaignDef != nullptr && FBattleProgression::IsCampaignCleared(State, EncounterSpecs);
}

bool UAscendantCampaignSubsystem::BeginFieldEncounter(
	int32 InEncounterIndex,
	FName InGuardianId,
	bool bInIsMilestoneGuardian,
	const FVector& InPlayerLocation,
	float InPlayerYaw)
{
	if (!ActiveCampaignDef || EncounterSpecs.IsEmpty())
	{
		return false;
	}

	int32 ResolvedIdx = INDEX_NONE;
	if (bInIsMilestoneGuardian)
	{
		if (!FBattleProgression::IsEncounterUnlocked(State, EncounterSpecs, InEncounterIndex))
		{
			return false;
		}
		ResolvedIdx = InEncounterIndex;
	}
	else
	{
		ResolvedIdx = FFieldSanctumLayout::ResolveRoamingEncounterIndex(State, EncounterSpecs, InEncounterIndex);
		if (!EncounterSpecs.IsValidIndex(ResolvedIdx))
		{
			return false;
		}
	}

	State.ActiveEncounterIndex = ResolvedIdx;

	const float NormalizedYaw = SanitizeYaw(InPlayerYaw);
	if (FFieldSanctumLayout::IsLocationWithinPlayableBounds(InPlayerLocation))
	{
		FieldState.bHasSavedFieldTransform = true;
		FieldState.PlayerLocation = InPlayerLocation;
		FieldState.PlayerYaw = NormalizedYaw;
	}
	else
	{
		FieldState.bHasSavedFieldTransform = false;
	}

	FieldReturnContext = FFieldReturnContext();
	FieldReturnContext.bActiveFieldEncounter = true;
	FieldReturnContext.bPendingReturnToField = false;
	FieldReturnContext.bLastBattleWon = false;
	FieldReturnContext.bWasMilestoneGuardian = bInIsMilestoneGuardian;
	FieldReturnContext.EngagedGuardianId = InGuardianId;
	FieldReturnContext.EncounterIndex = ResolvedIdx;
	FieldReturnContext.PreBattleLocation = InPlayerLocation;
	FieldReturnContext.PreBattleYaw = NormalizedYaw;
	return true;
}

void UAscendantCampaignSubsystem::CompleteFieldBattleVictory()
{
	if (FieldReturnContext.bWasMilestoneGuardian && !FieldReturnContext.EngagedGuardianId.IsNone())
	{
		FieldState.DefeatedGuardians.Add(FieldReturnContext.EngagedGuardianId);
	}
	FieldState.ThreatMeter = 0.0f;

	if (FieldReturnContext.bActiveFieldEncounter
		&& FFieldSanctumLayout::IsLocationWithinPlayableBounds(FieldReturnContext.PreBattleLocation))
	{
		FieldState.bHasSavedFieldTransform = true;
		FieldState.PlayerLocation = FieldReturnContext.PreBattleLocation;
		FieldState.PlayerYaw = SanitizeYaw(FieldReturnContext.PreBattleYaw);
	}
	else
	{
		FieldState.bHasSavedFieldTransform = false;
	}
	FieldReturnContext.bLastBattleWon = true;
}

void UAscendantCampaignSubsystem::CompleteFieldBattleDefeatOrRetreat(bool bInWasDefeat)
{
	FieldState.ThreatMeter = 0.0f;
	FieldState.bHasSavedFieldTransform = false;
	FieldReturnContext.bLastBattleWon = false;

	if (bInWasDefeat)
	{
		for (FHeroProgressState& Hero : State.Party)
		{
			Hero.CurrentHP = FMath::Max(1, Hero.CurrentHP);
		}
	}
}

void UAscendantCampaignSubsystem::RequestReturnToField()
{
	FieldReturnContext.bPendingReturnToField = true;
}

bool UAscendantCampaignSubsystem::ConsumePendingFieldReturn(
	FVector& OutSpawnLocation,
	float& OutSpawnYaw,
	float& OutGraceSeconds)
{
	if (!FieldReturnContext.bPendingReturnToField)
	{
		return false;
	}

	if (FieldState.bHasSavedFieldTransform && FFieldSanctumLayout::IsLocationWithinPlayableBounds(FieldState.PlayerLocation))
	{
		OutSpawnLocation = FieldState.PlayerLocation;
		OutSpawnYaw = SanitizeYaw(FieldState.PlayerYaw);
	}
	else
	{
		OutSpawnLocation = FFieldSanctumLayout::GetShrineSpawnLocation();
		OutSpawnYaw = FFieldSanctumLayout::GetShrineSpawnYaw();
	}

	OutGraceSeconds = FFieldThreatModel::DefaultPostBattleGraceSeconds;
	FieldReturnContext = FFieldReturnContext();
	return true;
}

void UAscendantCampaignSubsystem::ClearFieldReturnContext()
{
	FieldReturnContext = FFieldReturnContext();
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
	TArray<FName> FirstClearGearDrops;
	if (EncounterSpecs.IsValidIndex(State.ActiveEncounterIndex))
	{
		ClearedEncounterId = EncounterSpecs[State.ActiveEncounterIndex].EncounterId;
		Drops = EncounterSpecs[State.ActiveEncounterIndex].GuaranteedDrops;
		FirstClearGearDrops = EncounterSpecs[State.ActiveEncounterIndex].FirstClearGearDrops;
	}

	FBattleProgression::ApplyBattleVictory(
		State,
		HeroSpecs,
		InFinishedSim,
		InEarnedXP,
		Drops,
		ClearedEncounterId,
		OutSummary,
		GearCatalog,
		FirstClearGearDrops);
	OutSummary.bCampaignCleared = IsCampaignCleared();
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
	PopulateSaveGameFromState(State, FieldState, *SaveObj);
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
	if (!Loaded || Loaded->SaveVersion < 1 || Loaded->SaveVersion > UAscendantSaveGame::CurrentSaveVersion)
	{
		return false;
	}

	FCampaignState CandidateState = ConvertSaveGameToState(*Loaded);
	MigrateLegacyHeroIdsIfNeeded(CandidateState);
	MigrateLegacyGearIfNeeded(*Loaded, CandidateState);
	FBattleProgression::SanitizeLoadedState(CandidateState, HeroSpecs, ItemCatalog, EncounterSpecs, GearCatalog);
	FFieldWorldState CandidateFieldState = ConvertSaveGameToFieldState(*Loaded, CandidateState);
	State = MoveTemp(CandidateState);
	FieldState = MoveTemp(CandidateFieldState);
	FieldReturnContext = FFieldReturnContext();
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
	if (!Loaded || Loaded->SaveVersion < 1 || Loaded->SaveVersion > UAscendantSaveGame::CurrentSaveVersion)
	{
		return Summary;
	}

	FCampaignState CandidateState = ConvertSaveGameToState(*Loaded);
	if (ActiveCampaignDef)
	{
		MigrateLegacyHeroIdsIfNeeded(CandidateState);
		MigrateLegacyGearIfNeeded(*Loaded, CandidateState);
		FBattleProgression::SanitizeLoadedState(CandidateState, HeroSpecs, ItemCatalog, EncounterSpecs, GearCatalog);
		if (ActiveCampaignDef->Encounters.IsValidIndex(CandidateState.ActiveEncounterIndex))
		{
			Summary.ActiveEncounterName = ActiveCampaignDef->Encounters[CandidateState.ActiveEncounterIndex].DisplayName;
		}
		Summary.bCampaignCleared = FBattleProgression::IsCampaignCleared(CandidateState, EncounterSpecs);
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
		ActiveCampaignDef->BuildCoreSpecs(
			HeroSpecs,
			ItemCatalog,
			StartingInventory,
			EncounterSpecs,
			GearCatalog,
			StartingArmory);
	}
	else
	{
		HeroSpecs.Reset();
		ItemCatalog.Reset();
		StartingInventory.Reset();
		EncounterSpecs.Reset();
		GearCatalog.Reset();
		StartingArmory.Reset();
	}
}

void UAscendantCampaignSubsystem::MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const
{
	const bool bCampaignHasDart = HeroSpecs.ContainsByPredicate(
		[](const FHeroCampaignSpec& Spec) { return Spec.HeroId == TEXT("Dart"); });
	const bool bCampaignHasRhen = HeroSpecs.ContainsByPredicate(
		[](const FHeroCampaignSpec& Spec) { return Spec.HeroId == TEXT("Rhen"); });
	if (!bCampaignHasDart || bCampaignHasRhen)
	{
		return;
	}

	const bool bAlreadyHasDartEntry = InOutState.Party.ContainsByPredicate(
		[](const FHeroProgressState& Entry) { return Entry.HeroId == TEXT("Dart"); });
	if (bAlreadyHasDartEntry)
	{
		return;
	}

	for (FHeroProgressState& Entry : InOutState.Party)
	{
		if (Entry.HeroId == TEXT("Rhen"))
		{
			Entry.HeroId = TEXT("Dart");
			break;
		}
	}
}

void UAscendantCampaignSubsystem::MigrateLegacyGearIfNeeded(
	const UAscendantSaveGame& InSaveGame,
	FCampaignState& InOutState) const
{
	if (InSaveGame.SaveVersion >= 4 || !ActiveCampaignDef || GearCatalog.IsEmpty())
	{
		return;
	}

	for (const FBattleArmorySlot& Slot : StartingArmory)
	{
		FBattleProgression::AddGearToArmory(InOutState.Armory, Slot.GearId, Slot.Quantity);
	}
	for (FHeroProgressState& HeroState : InOutState.Party)
	{
		if (const FHeroCampaignSpec* Spec = HeroSpecs.FindByPredicate(
			[&HeroState](const FHeroCampaignSpec& S) { return S.HeroId == HeroState.HeroId; }))
		{
			HeroState.EquippedGear = Spec->StarterGear;
		}
	}
	for (const FEncounterCampaignSpec& Enc : EncounterSpecs)
	{
		if (InOutState.ClearedEncounters.Contains(Enc.EncounterId))
		{
			for (const FName GearId : Enc.FirstClearGearDrops)
			{
				FBattleProgression::AddGearToArmory(InOutState.Armory, GearId, 1);
			}
		}
	}
	if (InSaveGame.SaveVersion >= 2 && !InSaveGame.OpenedReliquaries.IsEmpty())
	{
		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
		for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
		{
			if (InSaveGame.OpenedReliquaries.Contains(Rel.ReliquaryId))
			{
				for (const FName GearId : Rel.GearItems)
				{
					FBattleProgression::AddGearToArmory(InOutState.Armory, GearId, 1);
				}
			}
		}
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
