#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "MovieSceneBindingReferences.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSequenceSeedSpec, "Ascendant.Game.Cinematics.SequenceSeed", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSequenceSeedSpec)

void FBattleSequenceSeedSpec::Define()
{
#if WITH_EDITOR
	It(TEXT("populates 3-shot LevelSequences for Default Dart Iselle and Brannoc aimed accurately at the hero"), [this]()
	{
		const EBattleAscendCameraProfile Profiles[] = {
			EBattleAscendCameraProfile::Default,
			EBattleAscendCameraProfile::Dart,
			EBattleAscendCameraProfile::Iselle,
			EBattleAscendCameraProfile::Brannoc
		};

		FTransform DartOrbitXf = FTransform::Identity;
		FTransform IselleOrbitXf = FTransform::Identity;
		FTransform BrannocOrbitXf = FTransform::Identity;

		for (EBattleAscendCameraProfile Profile : Profiles)
		{
			ULevelSequence* Seq = NewObject<ULevelSequence>(GetTransientPackage());
			TestTrue(TEXT("PopulateAscendLevelSequence succeeded"), UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(Seq, Profile));

			UMovieScene* MovieScene = Seq->GetMovieScene();
			if (!TestNotNull(TEXT("MovieScene initialized"), MovieScene))
			{
				continue;
			}

			TestEqual(TEXT("three camera cuts created"), MovieScene->GetCameraCutTrack() ? MovieScene->GetCameraCutTrack()->GetAllSections().Num() : 0, 3);
			// UE 5.8 CreateSpawnable creates custom spawnable bindings (Possessable + BindingReference) rather than legacy FMovieSceneSpawnable.
			TestEqual(TEXT("three camera bindings created"), static_cast<const UMovieScene*>(MovieScene)->GetBindings().Num(), 3);
			TestEqual(TEXT("three spawnable binding references created"), Seq->GetBindingReferences()->GetAllReferences().Num(), 3);

			const double DurationSec = MovieScene->GetTickResolution().AsSeconds(MovieScene->GetPlaybackRange().Size<FFrameNumber>());
			TestNearlyEqual(TEXT("playback duration is 2x60s"), static_cast<float>(DurationSec), 2.60f, 0.02f);

			// Verify camera aims toward the ascending hero focus region across all 3 shots
			const double SampleTimes[] = { 0.15, 0.70, 1.05, 1.65, 2.20 };
			const FVector HeroAimRegion(30.0, 0.0, 128.0);
			for (double SampleT : SampleTimes)
			{
				FTransform CamXf = FTransform::Identity;
				if (TestTrue(TEXT("evaluated active camera cut transform"), UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, SampleT, CamXf)))
				{
					const FVector ToHero = (HeroAimRegion - CamXf.GetLocation()).GetSafeNormal();
					const double AimDot = FVector::DotProduct(CamXf.GetRotation().GetForwardVector(), ToHero);
					TestTrue(
						FString::Printf(TEXT("profile %d at %.2fs aims toward hero (dot=%.3f)"), static_cast<int32>(Profile), SampleT, AimDot),
						AimDot > 0.88);
					TestTrue(TEXT("camera stays above floor"), CamXf.GetLocation().Z >= 35.0);
				}
			}

			if (Profile == EBattleAscendCameraProfile::Dart)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, DartOrbitXf);
			}
			else if (Profile == EBattleAscendCameraProfile::Iselle)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, IselleOrbitXf);
			}
			else if (Profile == EBattleAscendCameraProfile::Brannoc)
			{
				UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(Seq, 1.35, BrannocOrbitXf);
			}
		}

		// Confirm the 3 heroes have genuinely distinct Shot 2 camera choreographies
		TestTrue(TEXT("Dart and Iselle orbit trajectories differ"), FVector::Dist(DartOrbitXf.GetLocation(), IselleOrbitXf.GetLocation()) > 40.0);
		TestTrue(TEXT("Iselle and Brannoc orbit trajectories differ"), FVector::Dist(IselleOrbitXf.GetLocation(), BrannocOrbitXf.GetLocation()) > 40.0);
		TestTrue(TEXT("Dart and Brannoc orbit trajectories differ"), FVector::Dist(DartOrbitXf.GetLocation(), BrannocOrbitXf.GetLocation()) > 30.0);
	});

	It(TEXT("repopulates an existing LevelSequence cleanly without duplicating spawnables or camera cuts"), [this]()
	{
		ULevelSequence* Seq = NewObject<ULevelSequence>(GetTransientPackage());
		TestTrue(TEXT("initial PopulateAscendLevelSequence succeeded"), UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(Seq, EBattleAscendCameraProfile::Dart));
		TestTrue(TEXT("repeat PopulateAscendLevelSequence succeeded"), UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(Seq, EBattleAscendCameraProfile::Iselle));

		UMovieScene* MovieScene = Seq->GetMovieScene();
		if (TestNotNull(TEXT("MovieScene remains valid after repopulate"), MovieScene))
		{
			TestEqual(TEXT("still three camera cuts after repopulate"), MovieScene->GetCameraCutTrack() ? MovieScene->GetCameraCutTrack()->GetAllSections().Num() : 0, 3);
			TestEqual(TEXT("still three camera bindings after repopulate"), static_cast<const UMovieScene*>(MovieScene)->GetBindings().Num(), 3);
			TestEqual(TEXT("still three spawnable binding references after repopulate"), Seq->GetBindingReferences()->GetAllReferences().Num(), 3);
		}
	});
#endif
}

#endif
