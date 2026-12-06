#include "Battle/BattleDirector.h"
#include "Game/AscendantBattleGameMode.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Tests/AutomationCommon.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	class FPollArenaAutoPlayBattleCommand final : public IAutomationLatentCommand
	{
	public:
		static constexpr double MaxWaitSeconds = 240.0;

		explicit FPollArenaAutoPlayBattleCommand(FAutomationTestBase* InTest)
			: Test(InTest)
		{
		}

		virtual bool Update() override
		{
			if (!bStartedClock)
			{
				StartRealSeconds = FPlatformTime::Seconds();
				bStartedClock = true;
			}

			const double ElapsedSeconds = FPlatformTime::Seconds() - StartRealSeconds;
			if (ElapsedSeconds > MaxWaitSeconds)
			{
				if (Test)
				{
					Test->AddError(FString::Printf(
						TEXT("Timed out after %.1fs waiting for L_BattleArena auto-play battle to finish."),
						ElapsedSeconds));
				}
				return true;
			}

			UWorld* World = AutomationCommon::GetAnyGameWorld();
			if (!World || !World->HasBegunPlay() || !World->GetMapName().Contains(TEXT("L_BattleArena")))
			{
				return false;
			}

			AAscendantBattleGameMode* GameMode = World->GetAuthGameMode<AAscendantBattleGameMode>();
			if (!GameMode)
			{
				return false;
			}

			ABattleDirector* Director = GameMode->GetDirector();
			if (!Director)
			{
				if (Test)
				{
					Test->AddError(TEXT("AAscendantBattleGameMode has no ABattleDirector after L_BattleArena StartPlay."));
				}
				return true;
			}

			if (Director->GetFlowState() != EBattleFlowState::Finished)
			{
				return false;
			}

			if (Test)
			{
				Test->TestTrue(TEXT("simulation reached terminal phase"), Director->GetSimulation().IsOver());
				Test->TestEqual(TEXT("zero playback timeouts"), Director->GetFlow().GetPlaybackTimeoutCount(), 0);
			}
			return true;
		}

	private:
		FAutomationTestBase* Test = nullptr;
		double StartRealSeconds = 0.0;
		bool bStartedClock = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FArenaAutoPlayFullBattleTest,
	"ArenaE2E.AutoPlay.FullBattle",
	ASCENDANT_GAME_TEST_FLAGS)

bool FArenaAutoPlayFullBattleTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	if (!FPackageName::DoesPackageExist(TEXT("/Game/Maps/L_BattleArena")))
	{
		AddError(TEXT("Map /Game/Maps/L_BattleArena does not exist; run scripts/seed-content.sh before ArenaE2E."));
		return false;
	}

	AutomationOpenMap(TEXT("/Game/Maps/L_BattleArena?AutoPlay=1&Seed=7"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FPollArenaAutoPlayBattleCommand(this));
	return true;
}

#endif
