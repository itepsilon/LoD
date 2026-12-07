#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BattleProgression.h"
#include "AscendantCampaignSubsystem.generated.h"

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

	const UBattleEncounterDefinition* GetActiveEncounterDefinition() const;

	UFUNCTION(BlueprintCallable, Category="Campaign")
	bool SetActiveEncounterIndex(int32 InEncounterIndex);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	bool EquipHeroChainStrike(int32 InHeroIndex, FName InChainId);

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
	TArray<FHeroCampaignSpec> HeroSpecs;
	TArray<FBattleItemSpec> ItemCatalog;
	TArray<FBattleInventorySlot> StartingInventory;
	TArray<FEncounterCampaignSpec> EncounterSpecs;

	FString SlotPrefix = TEXT("AscendantSaveSlot_");

	void RebuildCoreSpecs();
	bool IsValidSlotIndex(int32 InSlotIndex) const;
	FString MakeSlotName(int32 InSlotIndex) const;
};
