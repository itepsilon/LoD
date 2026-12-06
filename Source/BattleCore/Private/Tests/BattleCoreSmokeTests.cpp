#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleCoreSmokeSpec, "Ascendant.BattleCore.Smoke", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCoreSmokeSpec)

void FBattleCoreSmokeSpec::Define()
{
	It(TEXT("runs inside the automation framework"), [this]()
	{
		TestTrue(TEXT("sanity"), true);
	});
}

#endif
