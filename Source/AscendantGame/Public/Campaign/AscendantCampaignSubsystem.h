#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BattleProgression.h"
#include "AscendantCampaignSubsystem.generated.h"

class UAscendantSaveGame;
class UCampaignDefinition;
class UBattleEncounterDefinition;
class FBattleSimulation;

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FAscendantSaveSlotSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	bool bOccupied = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	FString SavedTimestampUtc;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	int32 LeadHeroLevel = 1;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	int32 ClearedEncounterCount = 0;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	int32 PouchItemCount = 0;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	FText ActiveEncounterName;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Save")
	bool bCampaignCleared = false;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FFieldWorldState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	bool bHasSavedFieldTransform = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	FVector PlayerLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	float PlayerYaw = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	TSet<FName> OpenedReliquaries;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	TSet<FName> DefeatedGuardians;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	float ThreatMeter = 0.0f;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FFieldReturnContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	bool bActiveFieldEncounter = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	bool bPendingReturnToField = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	bool bLastBattleWon = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	bool bWasMilestoneGuardian = false;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	FName EngagedGuardianId;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	int32 EncounterIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	FVector PreBattleLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Campaign|Field")
	float PreBattleYaw = 0.0f;
};

UCLASS()
class ASCENDANTGAME_API UAscendantCampaignSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 NumSaveSlots = 3;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void InitializeWithDefinition(UCampaignDefinition* InDefinition);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void StartNewCampaign();

	UFUNCTION(BlueprintPure, Category="Campaign")
	UCampaignDefinition* GetCampaignDefinition() const { return ActiveCampaignDef.Get(); }

	const FCampaignState& GetState() const { return State; }
	FCampaignState& GetMutableStateForTesting() { return State; }

	const FFieldWorldState& GetFieldState() const { return FieldState; }
	const FFieldReturnContext& GetFieldReturnContext() const { return FieldReturnContext; }

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	void UpdateFieldTransformAndThreat(const FVector& InLocation, float InYaw, float InThreatMeter);

	UFUNCTION(BlueprintPure, Category="Campaign|Field")
	bool HasOpenedReliquary(FName InReliquaryId) const;

	bool GrantFieldReliquaryLoot(
		FName InReliquaryId,
		const TArray<FBattleInventorySlot>& InItems,
		int32& OutNeededSlots,
		const TArray<FName>& InGearIds = {});

	UFUNCTION(BlueprintPure, Category="Campaign|Field")
	bool IsGuardianDefeated(FName InGuardianId) const;

	UFUNCTION(BlueprintPure, Category="Campaign|Field")
	bool IsEncounterIndexUnlocked(int32 InEncounterIndex) const;

	UFUNCTION(BlueprintPure, Category="Campaign")
	bool IsCampaignCleared() const;

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	bool BeginFieldEncounter(
		int32 InEncounterIndex,
		FName InGuardianId,
		bool bInIsMilestoneGuardian,
		const FVector& InPlayerLocation,
		float InPlayerYaw);

	UFUNCTION(BlueprintPure, Category="Campaign|Field")
	bool HasActiveFieldEncounter() const { return FieldReturnContext.bActiveFieldEncounter; }

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	void CompleteFieldBattleVictory();

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	void CompleteFieldBattleDefeatOrRetreat(bool bInWasDefeat);

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	void RequestReturnToField();

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	bool ConsumePendingFieldReturn(FVector& OutSpawnLocation, float& OutSpawnYaw, float& OutGraceSeconds);

	UFUNCTION(BlueprintCallable, Category="Campaign|Field")
	void ClearFieldReturnContext();

	const UBattleEncounterDefinition* GetActiveEncounterDefinition() const;

	UFUNCTION(BlueprintCallable, Category="Campaign")
	bool SetActiveEncounterIndex(int32 InEncounterIndex);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	bool EquipHeroChainStrike(int32 InHeroIndex, FName InChainId);

	bool EquipHeroGear(int32 InHeroIndex, EBattleGearSlot InSlot, FName InGearId);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	bool UseCampItem(int32 InSlotIndex, int32 InTargetHeroIndex);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void RestAtCamp();

	bool BuildActiveBattleSetup(
		const FBattleSettings& InSettings,
		FBattleSetup& OutSetup,
		TArray<FString>& OutErrors) const;

	void RecordBattleVictory(
		const FBattleSimulation& InFinishedSim,
		int32 InEarnedXP,
		FVictorySummary& OutSummary);

	UFUNCTION(BlueprintCallable, Category="Campaign|Save")
	bool SaveToSlot(int32 InSlotIndex);

	UFUNCTION(BlueprintCallable, Category="Campaign|Save")
	bool LoadFromSlot(int32 InSlotIndex);

	UFUNCTION(BlueprintCallable, Category="Campaign|Save")
	bool DeleteSlot(int32 InSlotIndex);

	UFUNCTION(BlueprintPure, Category="Campaign|Save")
	FAscendantSaveSlotSummary GetSlotSummary(int32 InSlotIndex) const;

	void SetSlotPrefixForTesting(const FString& InPrefix) { SlotPrefix = InPrefix; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UCampaignDefinition> ActiveCampaignDef;

	FCampaignState State;
	FFieldWorldState FieldState;
	FFieldReturnContext FieldReturnContext;
	TArray<FHeroCampaignSpec> HeroSpecs;
	TArray<FBattleItemSpec> ItemCatalog;
	TArray<FBattleInventorySlot> StartingInventory;
	TArray<FEncounterCampaignSpec> EncounterSpecs;
	TArray<FBattleGearSpec> GearCatalog;
	TArray<FBattleArmorySlot> StartingArmory;

	FString SlotPrefix = TEXT("AscendantSaveSlot_");

	void RebuildCoreSpecs();
	void MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const;
	void MigrateLegacyGearIfNeeded(const UAscendantSaveGame& InSaveGame, FCampaignState& InOutState) const;
	bool IsValidSlotIndex(int32 InSlotIndex) const;
	FString MakeSlotName(int32 InSlotIndex) const;
};
