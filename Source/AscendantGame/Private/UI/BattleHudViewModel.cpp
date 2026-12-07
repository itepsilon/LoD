#include "UI/BattleHudViewModel.h"
#include "UI/BattleText.h"

TArray<FBattleStatusRow> FBattleHudViewModel::BuildStatusRows(
	const FBattleSimulation& Sim,
	EBattleSide Side,
	TFunctionRef<FText(int32)> NameOf)
{
	TArray<FBattleStatusRow> Rows;
	const int32 ActiveIndex = Sim.IsOver() ? INDEX_NONE : Sim.GetActiveCombatant();
	for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
	{
		const FCombatantState& State = Sim.GetCombatant(Index);
		if (State.Setup.Side != Side)
		{
			continue;
		}

		FBattleStatusRow& Row = Rows.AddDefaulted_GetRef();
		Row.CombatantIndex = Index;
		Row.Side = Side;
		Row.Name = NameOf(Index);
		Row.HP = State.HP;
		Row.MaxHP = State.Setup.Stats.MaxHP;
		Row.MP = State.MP;
		Row.MaxMP = State.Setup.Stats.MaxMP;
		Row.Spirit = State.Spirit;
		Row.Element = State.GetActiveElement();
		Row.ActiveStatuses = State.ActiveStatuses;
		Row.bAscended = State.IsAscended();
		Row.bDefending = State.bDefending;
		Row.bActive = (Index == ActiveIndex);
		Row.bAlive = State.IsAlive();
		Row.bIsBoss = State.Setup.IsBoss();
		Row.BossPhaseNumber = State.BossPhaseIndex + 1;
		Row.bJudgmentCharged = State.bJudgmentCharged;
	}
	return Rows;
}

TArray<FBattleTurnEntry> FBattleHudViewModel::BuildTurnOrder(
	const FBattleSimulation& Sim,
	TFunctionRef<FText(int32)> NameOf)
{
	TArray<FBattleTurnEntry> Entries;
	const TArray<int32> Order = Sim.PreviewTurnOrder(BattleRules::TurnPreviewLength);
	Entries.Reserve(Order.Num());
	for (const int32 CombatantIndex : Order)
	{
		if (CombatantIndex < 0 || CombatantIndex >= Sim.NumCombatants())
		{
			continue;
		}

		FBattleTurnEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.CombatantIndex = CombatantIndex;
		Entry.Side = Sim.GetCombatant(CombatantIndex).Setup.Side;
		Entry.Name = NameOf(CombatantIndex);
	}
	return Entries;
}

float FBattleHudViewModel::Fraction(int32 Value, int32 Max)
{
	if (Max <= 0)
	{
		return 0.0f;
	}
	return FMath::Clamp(static_cast<float>(Value) / static_cast<float>(Max), 0.0f, 1.0f);
}

FText FBattleHudViewModel::CommandLabel(EBattleCommand Command, bool bAscended)
{
	switch (Command)
	{
	case EBattleCommand::Attack:
		return BattleText::Get(bAscended ? TEXT("Cmd_AscendedStrike") : TEXT("Cmd_Attack"));
	case EBattleCommand::Defend:
		return BattleText::Get(TEXT("Cmd_Defend"));
	case EBattleCommand::Item:
		return BattleText::Get(TEXT("Cmd_Item"));
	case EBattleCommand::Ascend:
		return BattleText::Get(TEXT("Cmd_Ascend"));
	case EBattleCommand::Magic:
		return BattleText::Get(TEXT("Cmd_Magic"));
	}
	return FText::GetEmpty();
}

FText FBattleHudViewModel::ElementTag(EBattleElement Element)
{
	switch (Element)
	{
	case EBattleElement::Ember:
		return BattleText::Get(TEXT("Elem_Tag_Ember"));
	case EBattleElement::Gale:
		return BattleText::Get(TEXT("Elem_Tag_Gale"));
	case EBattleElement::Stone:
		return BattleText::Get(TEXT("Elem_Tag_Stone"));
	case EBattleElement::Astral:
		return BattleText::Get(TEXT("Elem_Tag_Astral"));
	case EBattleElement::Eclipse:
		return BattleText::Get(TEXT("Elem_Tag_Eclipse"));
	case EBattleElement::None:
	default:
		return FText::GetEmpty();
	}
}

FText FBattleHudViewModel::ElementDisplayName(EBattleElement Element)
{
	switch (Element)
	{
	case EBattleElement::Ember:   return BattleText::Get(TEXT("Elem_Ember"));
	case EBattleElement::Gale:    return BattleText::Get(TEXT("Elem_Gale"));
	case EBattleElement::Stone:   return BattleText::Get(TEXT("Elem_Stone"));
	case EBattleElement::Astral:  return BattleText::Get(TEXT("Elem_Astral"));
	case EBattleElement::Eclipse: return BattleText::Get(TEXT("Elem_Eclipse"));
	case EBattleElement::None:
	default:                      return FText::GetEmpty();
	}
}

FText FBattleHudViewModel::StatusTag(EBattleStatus Status)
{
	switch (Status)
	{
	case EBattleStatus::Burn:
		return BattleText::Get(TEXT("Status_Tag_Burn"));
	case EBattleStatus::Barrier:
		return BattleText::Get(TEXT("Status_Tag_Barrier"));
	case EBattleStatus::Sunder:
		return BattleText::Get(TEXT("Status_Tag_Sunder"));
	case EBattleStatus::Haste:
		return BattleText::Get(TEXT("Status_Tag_Haste"));
	case EBattleStatus::None:
	default:
		return FText::GetEmpty();
	}
}

FText FBattleHudViewModel::StatusDisplayName(EBattleStatus Status)
{
	switch (Status)
	{
	case EBattleStatus::Burn:
		return BattleText::Get(TEXT("Status_Burn"));
	case EBattleStatus::Barrier:
		return BattleText::Get(TEXT("Status_Barrier"));
	case EBattleStatus::Sunder:
		return BattleText::Get(TEXT("Status_Sunder"));
	case EBattleStatus::Haste:
		return BattleText::Get(TEXT("Status_Haste"));
	case EBattleStatus::None:
	default:
		return FText::GetEmpty();
	}
}

FText FBattleHudViewModel::StatusPlainName(EBattleStatus Status)
{
	FString Raw = StatusDisplayName(Status).ToString();
	while (Raw.EndsWith(TEXT("!")))
	{
		Raw.LeftChopInline(1);
	}
	return FText::FromString(MoveTemp(Raw));
}

FText FBattleHudViewModel::RomanNumeral(int32 InNumber)
{
	switch (InNumber)
	{
	case 1:
		return FText::FromString(TEXT("I"));
	case 2:
		return FText::FromString(TEXT("II"));
	case 3:
		return FText::FromString(TEXT("III"));
	default:
		return FText::AsNumber(InNumber);
	}
}
