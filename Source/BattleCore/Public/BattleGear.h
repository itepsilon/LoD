#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

enum class EBattleGearSlot : uint8
{
	Weapon,
	Armor,
	Relic
};

struct FGearStatBonus
{
	int32 MaxHP = 0;
	int32 Attack = 0;
	int32 Defense = 0;
	int32 Speed = 0;
	int32 MaxMP = 0;
};

struct FBattleGearSpec
{
	FName Id;
	EBattleGearSlot Slot = EBattleGearSlot::Weapon;
	FName RestrictedHeroId = NAME_None;
	FGearStatBonus StatBonus;
	EBattleElement WardElement = EBattleElement::None;
	EBattleStatus ImmuneStatus = EBattleStatus::None;
	float SpiritGainBonus = 0.0f;
	float SpellPowerBonus = 0.0f;
};

struct BATTLECORE_API FHeroGearLoadout
{
	FName WeaponId;
	FName ArmorId;
	FName RelicId;

	FName GetSlot(EBattleGearSlot InSlot) const;
	void SetSlot(EBattleGearSlot InSlot, FName InGearId);
};

struct FBattleArmorySlot
{
	FName GearId;
	int32 Quantity = 0;
};
