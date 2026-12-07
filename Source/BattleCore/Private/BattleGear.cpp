#include "BattleGear.h"

FName FHeroGearLoadout::GetSlot(EBattleGearSlot InSlot) const
{
	switch (InSlot)
	{
	case EBattleGearSlot::Weapon:
		return WeaponId;
	case EBattleGearSlot::Armor:
		return ArmorId;
	case EBattleGearSlot::Relic:
		return RelicId;
	}
	return NAME_None;
}

void FHeroGearLoadout::SetSlot(EBattleGearSlot InSlot, FName InGearId)
{
	switch (InSlot)
	{
	case EBattleGearSlot::Weapon:
		WeaponId = InGearId;
		break;
	case EBattleGearSlot::Armor:
		ArmorId = InGearId;
		break;
	case EBattleGearSlot::Relic:
		RelicId = InGearId;
		break;
	}
}

bool FCombatantPassives::HasElementWard(EBattleElement InElement) const
{
	const uint8 BitIndex = static_cast<uint8>(InElement);
	if (InElement == EBattleElement::None || BitIndex >= 8)
	{
		return false;
	}
	return (WardElementMask & static_cast<uint8>(1u << BitIndex)) != 0;
}

void FCombatantPassives::AddElementWard(EBattleElement InElement)
{
	const uint8 BitIndex = static_cast<uint8>(InElement);
	if (InElement == EBattleElement::None || BitIndex >= 8)
	{
		return;
	}
	WardElementMask |= static_cast<uint8>(1u << BitIndex);
}

bool FCombatantPassives::IsImmuneToStatus(EBattleStatus InStatus) const
{
	const uint8 BitIndex = static_cast<uint8>(InStatus);
	if (InStatus == EBattleStatus::None || BitIndex >= 8)
	{
		return false;
	}
	return (ImmuneStatusMask & static_cast<uint8>(1u << BitIndex)) != 0;
}

void FCombatantPassives::AddStatusImmunity(EBattleStatus InStatus)
{
	const uint8 BitIndex = static_cast<uint8>(InStatus);
	if (InStatus == EBattleStatus::None || BitIndex >= 8)
	{
		return;
	}
	ImmuneStatusMask |= static_cast<uint8>(1u << BitIndex);
}
