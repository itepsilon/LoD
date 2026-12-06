#include "Data/BattleSetupBuilder.h"
#include "Data/BattleDefinitions.h"
#include "BattleSetupValidator.h"

namespace
{
	void AppendUniqueErrors(const TArray<FString>& Source, TArray<FString>& Destination)
	{
		for (const FString& Error : Source)
		{
			Destination.AddUnique(Error);
		}
	}
}

FCombatantSetup FBattleSetupBuilder::MakeHeroSetup(const UCombatantDefinition& Hero)
{
	FCombatantSetup Setup;
	Setup.Id = Hero.CombatantId.IsNone() ? Hero.GetFName() : Hero.CombatantId;
	Setup.Side = EBattleSide::Party;
	Setup.Stats.MaxHP = Hero.MaxHP;
	Setup.Stats.Attack = Hero.Attack;
	Setup.Stats.Defense = Hero.Defense;
	Setup.Stats.Speed = Hero.Speed;
	if (const UChainStrikeDefinition* Equipped = Hero.GetEquippedChainStrike())
	{
		Setup.ChainStrike = Equipped->ToCore();
	}
	Setup.AscendedStrike = Hero.AscendedStrike.ToCore();
	return Setup;
}

FCombatantSetup FBattleSetupBuilder::MakeEnemySetup(const UEnemyDefinition& Enemy)
{
	FCombatantSetup Setup;
	Setup.Id = Enemy.EnemyId.IsNone() ? Enemy.GetFName() : Enemy.EnemyId;
	Setup.Side = EBattleSide::Enemy;
	Setup.Stats.MaxHP = Enemy.MaxHP;
	Setup.Stats.Attack = Enemy.Attack;
	Setup.Stats.Defense = Enemy.Defense;
	Setup.Stats.Speed = Enemy.Speed;
	Setup.Behavior.BasicWeight = Enemy.BasicWeight;
	Setup.Behavior.StrongWeight = Enemy.StrongWeight;
	Setup.Behavior.BuffWeight = Enemy.BuffWeight;
	Setup.Behavior.CounterChance = Enemy.CounterChance;
	Setup.XPReward = Enemy.XPReward;
	return Setup;
}

bool FBattleSetupBuilder::Build(
	const UBattleEncounterDefinition& Encounter,
	const FBattleSettings& Settings,
	FBattleSetup& OutSetup,
	TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	OutSetup = FBattleSetup();
	OutSetup.Settings = Settings;

	if (Encounter.Party.IsEmpty())
	{
		OutErrors.Add(TEXT("Encounter Party has no heroes"));
	}
	if (Encounter.Enemies.IsEmpty())
	{
		OutErrors.Add(TEXT("Encounter Enemies has no enemies"));
	}

	OutSetup.Combatants.Reserve(Encounter.Party.Num() + Encounter.Enemies.Num());
	for (int32 PartyIndex = 0; PartyIndex < Encounter.Party.Num(); ++PartyIndex)
	{
		const UCombatantDefinition* Hero = Encounter.Party[PartyIndex];
		if (!Hero)
		{
			OutErrors.Add(FString::Printf(TEXT("Encounter Party[%d] is null"), PartyIndex));
			continue;
		}
		if (!Hero->ChainStrikes.IsValidIndex(Hero->EquippedChainStrike))
		{
			OutErrors.Add(FString::Printf(
				TEXT("Hero '%s': EquippedChainStrike index %d is out of range (ChainStrikes count: %d)"),
				*Hero->GetName(),
				Hero->EquippedChainStrike,
				Hero->ChainStrikes.Num()));
			continue;
		}
		if (!Hero->ChainStrikes[Hero->EquippedChainStrike])
		{
			OutErrors.Add(FString::Printf(
				TEXT("Hero '%s': EquippedChainStrike index %d is null"),
				*Hero->GetName(),
				Hero->EquippedChainStrike));
			continue;
		}
		for (int32 ChainIndex = 0; ChainIndex < Hero->ChainStrikes.Num(); ++ChainIndex)
		{
			if (!Hero->ChainStrikes[ChainIndex])
			{
				OutErrors.Add(FString::Printf(
					TEXT("Hero '%s': ChainStrikes[%d] is null"),
					*Hero->GetName(),
					ChainIndex));
			}
		}
		OutSetup.Combatants.Add(MakeHeroSetup(*Hero));
	}

	for (int32 EnemyIndex = 0; EnemyIndex < Encounter.Enemies.Num(); ++EnemyIndex)
	{
		const UEnemyDefinition* Enemy = Encounter.Enemies[EnemyIndex];
		if (!Enemy)
		{
			OutErrors.Add(FString::Printf(TEXT("Encounter Enemies[%d] is null"), EnemyIndex));
			continue;
		}
		OutSetup.Combatants.Add(MakeEnemySetup(*Enemy));
	}

	if (!OutErrors.IsEmpty())
	{
		return false;
	}

	TArray<FString> ValidatorErrors;
	FBattleSetupValidator::Validate(OutSetup, ValidatorErrors);
	AppendUniqueErrors(ValidatorErrors, OutErrors);

	// Always validate with Timing Assist forced on so toggling Timing Assist mid-battle can never fail.
	FBattleSetup AssistSetup = OutSetup;
	AssistSetup.Settings.bTimingAssist = true;
	TArray<FString> AssistErrors;
	FBattleSetupValidator::Validate(AssistSetup, AssistErrors);
	AppendUniqueErrors(AssistErrors, OutErrors);

	// Also validate any additional authored Chain Strikes on each party member under Timing Assist.
	for (int32 PartyIndex = 0; PartyIndex < Encounter.Party.Num(); ++PartyIndex)
	{
		const UCombatantDefinition* Hero = Encounter.Party[PartyIndex];
		for (int32 ChainIndex = 0; ChainIndex < Hero->ChainStrikes.Num(); ++ChainIndex)
		{
			if (ChainIndex == Hero->EquippedChainStrike || !Hero->ChainStrikes[ChainIndex])
			{
				continue;
			}
			FBattleSetup ExtraChainSetup = AssistSetup;
			ExtraChainSetup.Combatants[PartyIndex].ChainStrike = Hero->ChainStrikes[ChainIndex]->ToCore();
			TArray<FString> ExtraErrors;
			FBattleSetupValidator::Validate(ExtraChainSetup, ExtraErrors);
			AppendUniqueErrors(ExtraErrors, OutErrors);
		}
	}

	return OutErrors.IsEmpty();
}
