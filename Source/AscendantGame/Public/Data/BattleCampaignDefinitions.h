#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BattleProgression.h"
#include "Data/BattleDefinitions.h"
#include "BattleCampaignDefinitions.generated.h"

class UChainStrikeDefinition;
class UBattleSpellDefinition;
class UCombatantDefinition;
class UBattleEncounterDefinition;

#if WITH_EDITOR
class FDataValidationContext;
#endif

UENUM(BlueprintType)
enum class EBattleConsumableEffect : uint8
{
	HealHP,
	RestoreSpirit,
	ReviveAlly,
	PartyHealHP,
	RestoreMP
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	EBattleConsumableEffect Effect = EBattleConsumableEffect::HealHP;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
	int32 Potency = 100;

	FName EffectiveId() const { return ItemId.IsNone() ? GetFName() : ItemId; }
	FBattleItemSpec ToCore() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

UENUM(BlueprintType)
enum class EBattleGearSlotType : uint8
{
	Weapon,
	Armor,
	Relic
};

inline EBattleGearSlot BattleGearSlotToCore(EBattleGearSlotType InSlot)
{
	switch (InSlot)
	{
	case EBattleGearSlotType::Weapon:
		return EBattleGearSlot::Weapon;
	case EBattleGearSlotType::Armor:
		return EBattleGearSlot::Armor;
	case EBattleGearSlotType::Relic:
		return EBattleGearSlot::Relic;
	}
	return EBattleGearSlot::Weapon;
}

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleGearDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FName GearId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	EBattleGearSlotType Slot = EBattleGearSlotType::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FName RestrictedHeroId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats", meta=(ClampMin="0"))
	int32 BonusMaxHP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusAttack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusDefense = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats", meta=(ClampMin="0"))
	int32 BonusMaxMP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives")
	EBattleElementType WardElement = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives")
	EBattleStatusType ImmuneStatus = EBattleStatusType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives", meta=(ClampMin="0.0"))
	float SpiritGainBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives", meta=(ClampMin="0.0"))
	float SpellPowerBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Visual")
	bool bOverrideWeaponTint = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Visual")
	FLinearColor WeaponTint = FLinearColor(0.95f, 0.78f, 0.28f, 1.0f);

	FName EffectiveId() const { return GearId.IsNone() ? GetFName() : GearId; }
	FBattleGearSpec ToCore() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCampaignGearStackDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armory")
	TObjectPtr<UBattleGearDefinition> Gear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armory", meta=(ClampMin="1"))
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FHeroChainUnlockDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain")
	TObjectPtr<UChainStrikeDefinition> ChainStrike;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain", meta=(ClampMin="1", ClampMax="10"))
	int32 UnlockLevel = 1;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FHeroSpellUnlockDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell")
	TObjectPtr<UBattleSpellDefinition> Spell;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spell", meta=(ClampMin="1", ClampMax="10"))
	int32 UnlockLevel = 1;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FHeroCampaignEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UCombatantDefinition> Hero;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TArray<FHeroChainUnlockDef> ChainUnlocks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TArray<FHeroSpellUnlockDef> SpellUnlocks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UBattleGearDefinition> StarterWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UBattleGearDefinition> StarterArmor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UBattleGearDefinition> StarterRelic;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCampaignItemStackDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory")
	TObjectPtr<UBattleItemDefinition> Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory", meta=(ClampMin="1"))
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCampaignEncounterEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	FName EncounterId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter", meta=(ClampMin="1"))
	int32 RecommendedLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	TObjectPtr<UBattleEncounterDefinition> Encounter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	TArray<FCampaignItemStackDef> GuaranteedDrops;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
	TArray<TObjectPtr<UBattleGearDefinition>> FirstClearGearDrops;
};

UCLASS(BlueprintType)
class ASCENDANTGAME_API UCampaignDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<FHeroCampaignEntry> Heroes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<TObjectPtr<UBattleItemDefinition>> Items;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<FCampaignItemStackDef> StartingInventory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<FCampaignEncounterEntry> Encounters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<TObjectPtr<UBattleGearDefinition>> GearCatalog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TArray<FCampaignGearStackDef> StartingArmory;

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void ClearAll();

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddItem(UBattleItemDefinition* InItem);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddStartingItem(UBattleItemDefinition* InItem, int32 InQuantity);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddGear(UBattleGearDefinition* InGear);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddStartingGear(UBattleGearDefinition* InGear, int32 InQuantity);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddHeroEntry(
		UCombatantDefinition* InHero,
		const TArray<UChainStrikeDefinition*>& InChains,
		const TArray<int32>& InUnlockLevels);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void SetHeroSpellUnlocks(
		int32 InHeroIndex,
		const TArray<UBattleSpellDefinition*>& InSpells,
		const TArray<int32>& InUnlockLevels);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void SetHeroStarterGear(
		int32 InHeroIndex,
		UBattleGearDefinition* InWeapon,
		UBattleGearDefinition* InArmor,
		UBattleGearDefinition* InRelic);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void AddEncounterEntry(
		FName InEncounterId,
		const FText& InDisplayName,
		int32 InRecommendedLevel,
		UBattleEncounterDefinition* InEncounter,
		const TArray<UBattleItemDefinition*>& InDropItems,
		const TArray<int32>& InDropQuantities);

	UFUNCTION(BlueprintCallable, Category="Campaign")
	void SetEncounterFirstClearGear(
		int32 InEncounterIndex,
		const TArray<UBattleGearDefinition*>& InGearDrops);

	void BuildCoreSpecs(
		TArray<FHeroCampaignSpec>& OutHeroSpecs,
		TArray<FBattleItemSpec>& OutCatalog,
		TArray<FBattleInventorySlot>& OutStartingInventory,
		TArray<FEncounterCampaignSpec>& OutEncounters) const;

	void BuildCoreSpecs(
		TArray<FHeroCampaignSpec>& OutHeroSpecs,
		TArray<FBattleItemSpec>& OutCatalog,
		TArray<FBattleInventorySlot>& OutStartingInventory,
		TArray<FEncounterCampaignSpec>& OutEncounters,
		TArray<FBattleGearSpec>& OutGearCatalog,
		TArray<FBattleArmorySlot>& OutStartingArmory) const;

	const UBattleItemDefinition* FindItemDefinition(FName InItemId) const;
	const UBattleGearDefinition* FindGearDefinition(FName InGearId) const;
	const UChainStrikeDefinition* FindChainDefinition(int32 InHeroIndex, FName InChainId) const;
	const UBattleSpellDefinition* FindSpellDefinition(int32 InHeroIndex, FName InSpellId) const;
	const UBattleSpellDefinition* FindAnySpellDefinition(FName InSpellId) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
