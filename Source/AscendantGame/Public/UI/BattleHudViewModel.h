#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "BattleSimulation.h"
#include "Battle/BattleFlow.h"

struct FBattleStatusRow
{
	int32 CombatantIndex = INDEX_NONE;
	EBattleSide Side = EBattleSide::Party;
	FText Name;
	int32 HP = 0;
	int32 MaxHP = 1;
	int32 MP = 0;
	int32 MaxMP = 0;
	int32 Spirit = 0;
	EBattleElement Element = EBattleElement::None;
	TArray<FActiveStatus> ActiveStatuses;
	bool bAscended = false;
	bool bDefending = false;
	bool bActive = false;
	bool bAlive = true;
	bool bIsBoss = false;
	int32 BossPhaseNumber = 1;
	bool bJudgmentCharged = false;
};

struct FBattleTurnEntry
{
	int32 CombatantIndex = INDEX_NONE;
	EBattleSide Side = EBattleSide::Party;
	FText Name;
};

struct ASCENDANTGAME_API FBattleHudViewModel
{
	static TArray<FBattleStatusRow> BuildStatusRows(const FBattleSimulation& Sim, EBattleSide Side, TFunctionRef<FText(int32)> NameOf);
	static TArray<FBattleTurnEntry> BuildTurnOrder(const FBattleSimulation& Sim, TFunctionRef<FText(int32)> NameOf);
	static float Fraction(int32 Value, int32 Max);
	static FText CommandLabel(EBattleCommand Command, bool bAscended);
	static FText ElementTag(EBattleElement Element);
	static FText ElementDisplayName(EBattleElement Element);
	static FText StatusTag(EBattleStatus Status);
	static FText StatusDisplayName(EBattleStatus Status);
	static FText StatusPlainName(EBattleStatus Status);
	static FText RomanNumeral(int32 InNumber);
};
