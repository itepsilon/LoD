#include "BattleSetupValidator.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSetupValidatorSpec, "Ascendant.BattleCore.SetupValidator", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSetupValidatorSpec)

void FBattleSetupValidatorSpec::Define()
{
	using namespace BattleTestFixtures;

	It(TEXT("accepts the standard one-versus-one setup"), [this]()
	{
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("valid"), FBattleSetupValidator::Validate(MakeOneVsOne(), ValidationErrors));
		TestEqual(TEXT("error count"), ValidationErrors.Num(), 0);
	});

	It(TEXT("rejects a setup without party combatants"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants.RemoveAt(0);
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("party combatant")));
	});

	It(TEXT("rejects a setup without enemy combatants"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants.RemoveAt(1);
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("enemy combatant")));
	});

	It(TEXT("rejects zero speed"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.Speed = 0;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("Speed")));
	});

	It(TEXT("rejects zero MaxHP"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.MaxHP = 0;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("MaxHP")));
	});

	It(TEXT("rejects a Chain Strike without beats"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats.Reset();
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("no beats")));
	});

	It(TEXT("rejects a Perfect window wider than the Good window"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[0].PerfectWindow = 0.2;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("PerfectWindow must not exceed")));
	});

	It(TEXT("rejects overlapping beat windows"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[1].TargetTime = 0.6;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("overlaps")));
	});

	It(TEXT("checks overlap using Timing Assist widened windows"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrike.Beats[1].TargetTime = 0.8;
		BattleSetup.Combatants[0].ChainStrike.Beats[2].TargetTime = 1.4;
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("valid without assist"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		BattleSetup.Settings.bTimingAssist = true;
		TestFalse(TEXT("invalid with assist"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("overlaps")));
	});

	It(TEXT("rejects enemy weights that sum to zero"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.BasicWeight = 0.0f;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("weights must sum")));
	});

	It(TEXT("rejects a counter chance above 1"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.5f;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("CounterChance")));
	});

	It(TEXT("rejects an input latency offset beyond 100 ms"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.InputLatencyOffset = 0.2;
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("InputLatencyOffset")));
	});

	It(TEXT("rejects an inverted dial zone"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].AscendedStrike.Zones[0] = FDialZone{ 0.5f, 0.4f };
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("zone 0")));
	});

	It(TEXT("rejects NaN InputLatencyOffset"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.InputLatencyOffset = std::numeric_limits<double>::quiet_NaN();
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("InputLatencyOffset")));
	});

	It(TEXT("rejects positive infinity SweepPeriod"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].AscendedStrike.SweepPeriod = std::numeric_limits<double>::infinity();
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("SweepPeriod")));
	});

	It(TEXT("rejects NaN enemy BasicWeight"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.BasicWeight = std::numeric_limits<float>::quiet_NaN();
		TArray<FString> ValidationErrors;
		TestFalse(TEXT("valid"), FBattleSetupValidator::Validate(BattleSetup, ValidationErrors));
		TestTrue(TEXT("message"), AnyContains(ValidationErrors, TEXT("weights")));
	});
}

#endif
