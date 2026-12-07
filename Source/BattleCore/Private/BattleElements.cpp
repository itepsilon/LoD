#include "BattleElements.h"
#include "BattleTypes.h"

EAffinityResult FBattleElements::EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem)
{
	if (AttackElem == EBattleElement::None || DefenderElem == EBattleElement::None)
	{
		return EAffinityResult::Neutral;
	}
	if (AttackElem == DefenderElem)
	{
		return EAffinityResult::Resist;
	}

	if ((AttackElem == EBattleElement::Ember && DefenderElem == EBattleElement::Gale)
		|| (AttackElem == EBattleElement::Gale && DefenderElem == EBattleElement::Stone)
		|| (AttackElem == EBattleElement::Stone && DefenderElem == EBattleElement::Ember)
		|| (AttackElem == EBattleElement::Astral && DefenderElem == EBattleElement::Eclipse)
		|| (AttackElem == EBattleElement::Eclipse && DefenderElem == EBattleElement::Astral))
	{
		return EAffinityResult::Weak;
	}

	return EAffinityResult::Neutral;
}

float FBattleElements::AffinityMultiplier(EAffinityResult Result)
{
	switch (Result)
	{
	case EAffinityResult::Weak:
		return BattleRules::ElementWeakMultiplier;
	case EAffinityResult::Resist:
		return BattleRules::ElementResistMultiplier;
	case EAffinityResult::Neutral:
	default:
		return 1.0f;
	}
}
