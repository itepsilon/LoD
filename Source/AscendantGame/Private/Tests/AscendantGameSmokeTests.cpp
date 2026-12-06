#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAscendantGameLinksBattleCoreTest,
	"Ascendant.Game.Smoke.ModuleLinksBattleCore",
	ASCENDANT_GAME_TEST_FLAGS)

bool FAscendantGameLinksBattleCoreTest::RunTest(const FString& Parameters)
{
	FBattleSimulation Sim;
	const ECommandResult Result = Sim.Start(AscendantTestFixtures::MakeOneVsOne());
	TestTrue(TEXT("simulation starts"), Result == ECommandResult::Ok);
	TestTrue(TEXT("awaiting command"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	return true;
}

#endif
