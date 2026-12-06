#include "BattleSetupValidator.h"

namespace
{
	void ValidateChainStrike(const FString& Label, const FChainStrikeDefinition& Chain, double WindowScale, TArray<FString>& OutErrors)
	{
		if (Chain.Beats.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Chain Strike '%s' has no beats"), *Label, *Chain.Id.ToString()));
			return;
		}
		for (int32 BeatIndex = 0; BeatIndex < Chain.Beats.Num(); ++BeatIndex)
		{
			const FBeatDefinition& Beat = Chain.Beats[BeatIndex];
			if (!FMath::IsFinite(Beat.TargetTime) || Beat.TargetTime < 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d TargetTime must be finite and not negative"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.PerfectWindow) || Beat.PerfectWindow <= 0.0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must be finite and greater than 0"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.GoodWindow) || (FMath::IsFinite(Beat.PerfectWindow) && Beat.PerfectWindow > Beat.GoodWindow))
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d PerfectWindow must not exceed GoodWindow and GoodWindow must be finite"), *Label, BeatIndex));
			}
			if (!FMath::IsFinite(Beat.DamageMultiplier) || Beat.DamageMultiplier <= 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d DamageMultiplier must be finite and greater than 0"), *Label, BeatIndex));
			}
			if (Beat.SpiritGain < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: beat %d SpiritGain must not be negative"), *Label, BeatIndex));
			}
			if (BeatIndex > 0)
			{
				const FBeatDefinition& Previous = Chain.Beats[BeatIndex - 1];
				if (FMath::IsFinite(Previous.TargetTime) && FMath::IsFinite(Previous.GoodWindow)
					&& FMath::IsFinite(Beat.TargetTime) && FMath::IsFinite(Beat.GoodWindow))
				{
					const double PreviousEnd = Previous.TargetTime + Previous.GoodWindow * WindowScale;
					const double CurrentStart = Beat.TargetTime - Beat.GoodWindow * WindowScale;
					if (CurrentStart < PreviousEnd)
					{
						OutErrors.Add(FString::Printf(TEXT("%s: beat %d timing window overlaps beat %d"), *Label, BeatIndex, BeatIndex - 1));
					}
				}
			}
		}
	}

	void ValidateAscendedStrike(const FString& Label, const FAscendedStrikeDefinition& Dial, TArray<FString>& OutErrors)
	{
		if (!FMath::IsFinite(Dial.SweepPeriod) || Dial.SweepPeriod <= 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike SweepPeriod must be greater than 0"), *Label));
		}
		if (Dial.Zones.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike needs at least one zone"), *Label));
		}
		for (int32 ZoneIndex = 0; ZoneIndex < Dial.Zones.Num(); ++ZoneIndex)
		{
			const FDialZone& Zone = Dial.Zones[ZoneIndex];
			if (!FMath::IsFinite(Zone.Start) || !FMath::IsFinite(Zone.End)
				|| Zone.Start < 0.0f || Zone.Start >= Zone.End || Zone.End > 1.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike zone %d must satisfy 0 <= Start < End <= 1"), *Label, ZoneIndex));
			}
		}
		if (Dial.MaxPresses <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MaxPresses must be greater than 0"), *Label));
		}
		if (!FMath::IsFinite(Dial.MoveMultiplier) || Dial.MoveMultiplier <= 0.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Ascended Strike MoveMultiplier must be greater than 0"), *Label));
		}
	}

	void ValidateBehavior(const FString& Label, const FEnemyBehavior& Behavior, TArray<FString>& OutErrors)
	{
		const bool bWeightsFinite = FMath::IsFinite(Behavior.BasicWeight)
			&& FMath::IsFinite(Behavior.StrongWeight)
			&& FMath::IsFinite(Behavior.BuffWeight);
		if (!bWeightsFinite)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must be finite"), *Label));
		}
		else
		{
			if (Behavior.BasicWeight < 0.0f || Behavior.StrongWeight < 0.0f || Behavior.BuffWeight < 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must not be negative"), *Label));
			}
			if (Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight <= 0.0f)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: enemy action weights must sum to more than 0"), *Label));
			}
		}
		if (!FMath::IsFinite(Behavior.CounterChance) || Behavior.CounterChance < 0.0f || Behavior.CounterChance > 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: CounterChance must be between 0 and 1"), *Label));
		}
	}
}

bool FBattleSetupValidator::Validate(const FBattleSetup& Setup, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!FMath::IsFinite(Setup.Settings.InputLatencyOffset)
		|| FMath::Abs(Setup.Settings.InputLatencyOffset) > BattleRules::MaxInputLatencyOffset)
	{
		OutErrors.Add(FString::Printf(TEXT("InputLatencyOffset %.3f must be within +/-%.3f seconds"),
			Setup.Settings.InputLatencyOffset, BattleRules::MaxInputLatencyOffset));
	}

	const double WindowScale = Setup.Settings.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
	int32 NumParty = 0;
	int32 NumEnemies = 0;

	for (int32 Index = 0; Index < Setup.Combatants.Num(); ++Index)
	{
		const FCombatantSetup& Combatant = Setup.Combatants[Index];
		const FString Label = FString::Printf(TEXT("Combatant %d (%s)"), Index, *Combatant.Id.ToString());

		if (Combatant.Stats.MaxHP <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: MaxHP must be greater than 0"), *Label));
		}
		if (Combatant.Stats.Attack < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Attack must not be negative"), *Label));
		}
		if (Combatant.Stats.Defense < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Defense must not be negative"), *Label));
		}
		if (Combatant.Stats.Speed <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Speed must be greater than 0"), *Label));
		}

		if (Combatant.Side == EBattleSide::Party)
		{
			++NumParty;
			ValidateChainStrike(Label, Combatant.ChainStrike, WindowScale, OutErrors);
			ValidateAscendedStrike(Label, Combatant.AscendedStrike, OutErrors);
			if (Combatant.ChainStrikeCompletions < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: ChainStrikeCompletions must not be negative"), *Label));
			}
		}
		else
		{
			++NumEnemies;
			ValidateBehavior(Label, Combatant.Behavior, OutErrors);
			if (Combatant.XPReward < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("%s: XPReward must not be negative"), *Label));
			}
		}
	}

	if (NumParty == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one party combatant"));
	}
	if (NumEnemies == 0)
	{
		OutErrors.Add(TEXT("Setup needs at least one enemy combatant"));
	}
	return OutErrors.IsEmpty();
}
