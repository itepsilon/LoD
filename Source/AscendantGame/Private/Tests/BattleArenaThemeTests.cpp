#include "Data/BattleArenaTheme.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Engine/StaticMesh.h"
#include "LevelSequence.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleArenaThemeSpec, "Ascendant.Game.Data.ArenaTheme", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleArenaThemeSpec)

void FBattleArenaThemeSpec::Define()
{
	It(TEXT("stores and resolves arena meshes materials and preloaded assets quietly"), [this]()
	{
		UBattleArenaTheme* Theme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* BasicMat = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!TestNotNull(TEXT("Cube loaded"), Cube)
			|| !TestNotNull(TEXT("Cylinder loaded"), Cylinder)
			|| !TestNotNull(TEXT("BasicShapeMaterial loaded"), BasicMat))
		{
			return;
		}

		Theme->SetMeshes(Cylinder, Cylinder, Cube, Cube, Cube, Cube, Cube);
		Theme->SetMaterials(BasicMat, BasicMat, BasicMat);

		TestEqual(TEXT("DaisMesh resolved"), Theme->ResolveDaisMesh(), Cylinder);
		TestEqual(TEXT("RuneRingMesh resolved"), Theme->ResolveRuneRingMesh(), Cylinder);
		TestEqual(TEXT("ColumnMesh resolved"), Theme->ResolveColumnMesh(), Cube);
		TestEqual(TEXT("BrokenArchMesh resolved"), Theme->ResolveBrokenArchMesh(), Cube);
		TestEqual(TEXT("BalustradeMesh resolved"), Theme->ResolveBalustradeMesh(), Cube);
		TestEqual(TEXT("BrazierMesh resolved"), Theme->ResolveBrazierMesh(), Cube);
		TestEqual(TEXT("MonolithMesh resolved"), Theme->ResolveMonolithMesh(), Cube);
		TestEqual(TEXT("StoneMaterial resolved"), Theme->ResolveStoneMaterial(), BasicMat);
		TestEqual(TEXT("TrimMaterial resolved"), Theme->ResolveTrimMaterial(), BasicMat);
		TestEqual(TEXT("RuneEmissiveMaterial resolved"), Theme->ResolveRuneEmissiveMaterial(), BasicMat);

		TArray<TObjectPtr<UObject>> Preloaded;
		Theme->CollectPreloadedAssets(Preloaded);
		TestEqual(TEXT("three unique assets preloaded"), Preloaded.Num(), 3);

		// Bogus soft path resolves quietly to nullptr without warnings
		Theme->DaisMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/DoesNotExist/SM_Missing.SM_Missing")));
		TestNull(TEXT("missing soft mesh returns nullptr quietly"), Theme->ResolveDaisMesh());
	});

	It(TEXT("links ArenaTheme and Ascend LevelSequence slots on encounter hero and juice definitions"), [this]()
	{
		UBattleArenaTheme* ArenaTheme = NewObject<UBattleArenaTheme>(GetTransientPackage());
		ULevelSequence* DefaultSeq = NewObject<ULevelSequence>(GetTransientPackage());
		ULevelSequence* HeroSeq = NewObject<ULevelSequence>(GetTransientPackage());

		UBattleJuiceTheme* Juice = NewObject<UBattleJuiceTheme>(GetTransientPackage());
		Juice->SetDefaultAscendSequence(DefaultSeq);
		TestEqual(TEXT("Juice resolves DefaultAscendSequence"), Juice->ResolveDefaultAscendSequence(), DefaultSeq);

		UCombatantDefinition* Hero = NewObject<UCombatantDefinition>(GetTransientPackage());
		Hero->SetAscendSequenceOverride(HeroSeq);
		TestEqual(TEXT("Hero resolves AscendSequenceOverride"), Hero->ResolveAscendSequence(), HeroSeq);

		UBattleEncounterDefinition* Encounter = NewObject<UBattleEncounterDefinition>(GetTransientPackage());
		Encounter->SetArenaTheme(ArenaTheme);
		TestEqual(TEXT("Encounter resolves ArenaTheme"), Encounter->ResolveArenaTheme(), ArenaTheme);
	});
}

#endif
