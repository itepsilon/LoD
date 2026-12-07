#include "Data/BattleSetupBuilder.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "BattleProgression.h"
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

	void ValidateSetupAndAssist(const FBattleSetup& InSetup, TArray<FString>& OutErrors)
	{
		TArray<FString> ValidatorErrors;
		FBattleSetupValidator::Validate(InSetup, ValidatorErrors);
		AppendUniqueErrors(ValidatorErrors, OutErrors);

		// Always validate with Timing Assist forced on so toggling Timing Assist mid-battle can never fail.
		FBattleSetup AssistSetup = InSetup;
		AssistSetup.Settings.bTimingAssist = true;
		TArray<FString> AssistErrors;
		FBattleSetupValidator::Validate(AssistSetup, AssistErrors);
		AppendUniqueErrors(AssistErrors, OutErrors);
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
	Setup.Stats.MaxMP = Hero.MaxMP;
	Setup.Element = BattleElementToCore(Hero.Element);
	if (const UChainStrikeDefinition* Equipped = Hero.GetEquippedChainStrike())
	{
		Setup.ChainStrike = Equipped->ToCore();
	}
	Setup.AscendedStrike = Hero.AscendedStrike.ToCore();
	Setup.Spells.Reserve(Hero.Spells.Num());
	for (const TObjectPtr<UBattleSpellDefinition>& Spell : Hero.Spells)
	{
		if (Spell)
		{
			Setup.Spells.Add(Spell->ToCore());
		}
	}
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
	Setup.Element = BattleElementToCore(Enemy.Element);
	Setup.Behavior.BasicWeight = Enemy.BasicWeight;
	Setup.Behavior.StrongWeight = Enemy.StrongWeight;
	Setup.Behavior.BuffWeight = Enemy.BuffWeight;
	Setup.Behavior.CounterChance = Enemy.CounterChance;
	Setup.XPReward = Enemy.XPReward;
	Setup.StrongAttackStatus = BattleStatusToCore(Enemy.StrongAttackStatus);
	Setup.BossPhases.Reserve(Enemy.BossPhases.Num());
	for (const FBossPhaseSpecDef& PhaseDef : Enemy.BossPhases)
	{
		Setup.BossPhases.Add(PhaseDef.ToCore());
	}
	Setup.BossJudgment.DamageMultiplier = Enemy.JudgmentDamageMultiplier;
	Setup.BossJudgment.CooldownTurns = Enemy.JudgmentCooldownTurns;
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
		for (int32 SpellIndex = 0; SpellIndex < Hero->Spells.Num(); ++SpellIndex)
		{
			if (!Hero->Spells[SpellIndex])
			{
				OutErrors.Add(FString::Printf(
					TEXT("Hero '%s': Spells[%d] is null"),
					*Hero->GetName(),
					SpellIndex));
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

	ValidateSetupAndAssist(OutSetup, OutErrors);

	FBattleSetup AssistSetup = OutSetup;
	AssistSetup.Settings.bTimingAssist = true;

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

bool FBattleSetupBuilder::BuildForCampaign(
	const UBattleEncounterDefinition& Encounter,
	const UCampaignDefinition& CampaignDef,
	const FCampaignState& CampaignState,
	const FBattleSettings& Settings,
	FBattleSetup& OutSetup,
	TArray<FString>& OutErrors)
{
	if (!Build(Encounter, Settings, OutSetup, OutErrors))
	{
		return false;
	}

	TArray<FHeroCampaignSpec> HeroSpecs;
	TArray<FBattleItemSpec> Catalog;
	TArray<FBattleInventorySlot> UnusedStarting;
	TArray<FEncounterCampaignSpec> UnusedEncounters;
	TArray<FBattleGearSpec> GearCatalog;
	TArray<FBattleArmorySlot> UnusedStartingArmory;
	CampaignDef.BuildCoreSpecs(HeroSpecs, Catalog, UnusedStarting, UnusedEncounters, GearCatalog, UnusedStartingArmory);

	OutSetup.ItemCatalog = MoveTemp(Catalog);
	OutSetup.Inventory = CampaignState.Inventory;

	for (FCombatantSetup& Combatant : OutSetup.Combatants)
	{
		if (Combatant.Side != EBattleSide::Party)
		{
			continue;
		}

		const FHeroProgressState* HeroState = CampaignState.Party.FindByPredicate(
			[&Combatant](const FHeroProgressState& Entry) { return Entry.HeroId == Combatant.Id; });
		if (!HeroState)
		{
			continue;
		}

		const int32 CampaignHeroIdx = HeroSpecs.IndexOfByPredicate(
			[&Combatant](const FHeroCampaignSpec& Spec) { return Spec.HeroId == Combatant.Id; });
		const FCombatantStats BaseStats = (CampaignHeroIdx != INDEX_NONE)
			? HeroSpecs[CampaignHeroIdx].BaseStats
			: Combatant.Stats;

		Combatant.Stats = FBattleProgression::ComputeEffectiveStats(BaseStats, HeroState->Level, HeroState->EquippedGear, GearCatalog);
		Combatant.Passives = FBattleProgression::ComputeEffectivePassives(HeroState->EquippedGear, GearCatalog);
		Combatant.InitialHP = FMath::Clamp(HeroState->CurrentHP, 1, Combatant.Stats.MaxHP);
		Combatant.InitialMP = FMath::Clamp(HeroState->CurrentMP, 0, Combatant.Stats.MaxMP);
		Combatant.InitialSpirit = FMath::Clamp(HeroState->CurrentSpirit, 0, BattleRules::MaxSpirit);

		const int32 DefHeroIdx = CampaignDef.Heroes.IndexOfByPredicate(
			[&Combatant](const FHeroCampaignEntry& Entry)
			{
				if (!Entry.Hero)
				{
					return false;
				}
				const FName EntryId = Entry.Hero->CombatantId.IsNone() ? Entry.Hero->GetFName() : Entry.Hero->CombatantId;
				return EntryId == Combatant.Id;
			});
		if (DefHeroIdx != INDEX_NONE)
		{
			if (const UChainStrikeDefinition* ChainDef = CampaignDef.FindChainDefinition(DefHeroIdx, HeroState->EquippedChainId))
			{
				Combatant.ChainStrike = ChainDef->ToCore();
			}

			const TArray<FHeroSpellUnlockDef>& SpellUnlocks = CampaignDef.Heroes[DefHeroIdx].SpellUnlocks;
			if (!SpellUnlocks.IsEmpty())
			{
				Combatant.Spells.Reset();
				Combatant.Spells.Reserve(SpellUnlocks.Num());
				for (const FHeroSpellUnlockDef& Unlock : SpellUnlocks)
				{
					if (Unlock.Spell && HeroState->Level >= Unlock.UnlockLevel)
					{
						Combatant.Spells.Add(Unlock.Spell->ToCore());
					}
				}
			}
		}

		Combatant.ChainStrikeCompletions = FMath::Max(0, HeroState->ChainCompletions.FindRef(Combatant.ChainStrike.Id));
	}

	ValidateSetupAndAssist(OutSetup, OutErrors);
	return OutErrors.IsEmpty();
}
