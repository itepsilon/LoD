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
		Row.Spirit = State.Spirit;
		Row.bAscended = State.IsAscended();
		Row.bDefending = State.bDefending;
		Row.bActive = (Index == ActiveIndex);
		Row.bAlive = State.IsAlive();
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
	}
	return FText::GetEmpty();
}
