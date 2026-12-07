#include "Cinematics/BattleSequenceSeedLibrary.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "UObject/Package.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Math/RotationMatrix.h"
#include "Misc/PackageName.h"

namespace
{
	struct FCameraPoseKey
	{
		double TimeSeconds = 0.0;
		FVector Location = FVector::ZeroVector;
		FVector LookAt = FVector(0.0, 0.0, 128.0);
	};

	struct FShotSpec
	{
		const TCHAR* Name = TEXT("Cam_Shot");
		float FocalLengthMm = 35.0f;
		double StartSeconds = 0.0;
		double EndSeconds = 1.0;
		TArray<FCameraPoseKey> Keys;
	};

	FRotator AimAtTarget(const FVector& CamLocation, const FVector& TargetLocation)
	{
		const FVector AimDir = (TargetLocation - CamLocation).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		return FRotationMatrix::MakeFromXZ(AimDir, FVector::UpVector).Rotator();
	}

	void BuildProfileShots(EBattleAscendCameraProfile InProfile, TArray<FShotSpec>& OutShots)
	{
		OutShots.Reset();

		// Shot 1 (0.00 - 0.85 s): Low heroic push-in on hands/weapon & chest gathering Spirit energy
		FShotSpec Shot1;
		Shot1.Name = TEXT("Cam_CloseUp");
		Shot1.FocalLengthMm = 35.0f;
		Shot1.StartSeconds = 0.00;
		Shot1.EndSeconds = 0.85;
		Shot1.Keys = {
			{ 0.00, FVector(165.0, 130.0, 82.0), FVector(10.0, 0.0, 118.0) },
			{ 0.85, FVector(128.0, 96.0, 102.0), FVector(12.0, 0.0, 128.0) }
		};
		OutShots.Add(Shot1);

		// Shot 2 (0.85 - 1.85 s): Per-hero signature transformation crane / orbit reveal
		FShotSpec Shot2;
		Shot2.Name = TEXT("Cam_OrbitReveal");
		Shot2.FocalLengthMm = 28.0f;
		Shot2.StartSeconds = 0.85;
		Shot2.EndSeconds = 1.85;
		switch (InProfile)
		{
		case EBattleAscendCameraProfile::Rhen:
			// Blazing low-to-high rising cleave reveal
			Shot2.Keys = {
				{ 0.85, FVector(190.0, -145.0, 68.0), FVector(15.0, 0.0, 126.0) },
				{ 1.35, FVector(85.0, 225.0, 148.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-140.0, 240.0, 210.0), FVector(35.0, 0.0, 136.0) }
			};
			break;

		case EBattleAscendCameraProfile::Iselle:
			// Swift 150-degree aerial spiral crane
			Shot2.Keys = {
				{ 0.85, FVector(230.0, 155.0, 185.0), FVector(15.0, 0.0, 132.0) },
				{ 1.35, FVector(-65.0, 265.0, 235.0), FVector(20.0, 0.0, 136.0) },
				{ 1.85, FVector(-205.0, 140.0, 155.0), FVector(35.0, 0.0, 132.0) }
			};
			break;

		case EBattleAscendCameraProfile::Brannoc:
			// Earth-shaking low anvil push & imposing upward tilt
			Shot2.FocalLengthMm = 24.0f;
			Shot2.Keys = {
				{ 0.85, FVector(175.0, 180.0, 52.0), FVector(15.0, 0.0, 126.0) },
				{ 1.35, FVector(115.0, 245.0, 62.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-95.0, 275.0, 118.0), FVector(35.0, 0.0, 136.0) }
			};
			break;

		case EBattleAscendCameraProfile::Default:
		default:
			Shot2.Keys = {
				{ 0.85, FVector(195.0, -110.0, 95.0), FVector(15.0, 0.0, 128.0) },
				{ 1.35, FVector(65.0, 235.0, 150.0), FVector(20.0, 0.0, 134.0) },
				{ 1.85, FVector(-135.0, 225.0, 175.0), FVector(35.0, 0.0, 134.0) }
			};
			break;
		}
		OutShots.Add(Shot2);

		// Shot 3 (1.85 - 2.60 s): Dramatic over-the-shoulder heroic lock toward the enemy line
		FShotSpec Shot3;
		Shot3.Name = TEXT("Cam_HeroLock");
		Shot3.FocalLengthMm = 40.0f;
		Shot3.StartSeconds = 1.85;
		Shot3.EndSeconds = UBattleSequenceSeedLibrary::SequenceLengthSeconds;
		Shot3.Keys = {
			{ 1.85, FVector(-225.0, 185.0, 150.0), FVector(65.0, 0.0, 132.0) },
			{ UBattleSequenceSeedLibrary::SequenceLengthSeconds, FVector(-255.0, 215.0, 158.0), FVector(85.0, 0.0, 130.0) }
		};
		OutShots.Add(Shot3);
	}
}
#endif

bool UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(ULevelSequence* InSequence, EBattleAscendCameraProfile InProfile)
{
#if WITH_EDITOR
	if (!InSequence)
	{
		return false;
	}

	// Detach any prior MovieScene cleanly so repeated seeding overwrites stale bindings/tracks without check(!MovieScene) or duplicates.
	if (InSequence->MovieScene)
	{
		const TArray<FMovieSceneBinding>& ExistingBindings = static_cast<const UMovieScene*>(InSequence->MovieScene)->GetBindings();
		for (const FMovieSceneBinding& Binding : ExistingBindings)
		{
			InSequence->UnbindPossessableObjects(Binding.GetObjectGuid());
		}
		InSequence->MovieScene->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		InSequence->MovieScene = nullptr;
	}

	InSequence->Initialize();
	UMovieScene* MovieScene = InSequence->GetMovieScene();
	if (!MovieScene)
	{
		return false;
	}

	const FFrameRate TickRes(24000, 1);
	const FFrameRate DisplayRate(60, 1);
	MovieScene->SetTickResolutionDirectly(TickRes);
	MovieScene->SetDisplayRate(DisplayRate);

	const FFrameNumber StartFrame(0);
	const FFrameNumber EndFrame = TickRes.AsFrameNumber(SequenceLengthSeconds);
	MovieScene->SetPlaybackRange(TRange<FFrameNumber>(StartFrame, EndFrame));

	if (UMovieSceneTrack* ExistingCut = MovieScene->GetCameraCutTrack())
	{
		MovieScene->RemoveCameraCutTrack();
		(void)ExistingCut;
	}
	UMovieSceneCameraCutTrack* CutTrack = Cast<UMovieSceneCameraCutTrack>(
		MovieScene->AddCameraCutTrack(UMovieSceneCameraCutTrack::StaticClass()));
	if (!CutTrack)
	{
		return false;
	}

	TArray<FShotSpec> Shots;
	BuildProfileShots(InProfile, Shots);

	for (const FShotSpec& Shot : Shots)
	{
		ACineCameraActor* TemplateCam = NewObject<ACineCameraActor>(
			GetTransientPackage(),
			MakeUniqueObjectName(GetTransientPackage(), ACineCameraActor::StaticClass(), FName(Shot.Name)));
		if (UCineCameraComponent* CineComp = TemplateCam->GetCineCameraComponent())
		{
			CineComp->bConstrainAspectRatio = false;
			CineComp->SetCurrentFocalLength(Shot.FocalLengthMm);
			CineComp->FocusSettings.FocusMethod = ECameraFocusMethod::Disable;
		}

		const FGuid CamGuid = static_cast<UMovieSceneSequence*>(InSequence)->CreateSpawnable(TemplateCam);
		if (!CamGuid.IsValid())
		{
			return false;
		}

		UMovieScene3DTransformTrack* TransformTrack = MovieScene->AddTrack<UMovieScene3DTransformTrack>(CamGuid);
		UMovieScene3DTransformSection* TransformSection = TransformTrack
			? Cast<UMovieScene3DTransformSection>(TransformTrack->CreateNewSection())
			: nullptr;
		if (!TransformTrack || !TransformSection)
		{
			return false;
		}

		TransformSection->SetRange(TRange<FFrameNumber>::All());
		TransformSection->SetUseQuaternionInterpolation(true);
		TransformTrack->AddSection(*TransformSection);

		TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSection->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
		if (Channels.Num() < 9)
		{
			return false;
		}

		bool bHasPrevRot = false;
		double PrevRoll = 0.0;
		double PrevPitch = 0.0;
		double PrevYaw = 0.0;

		for (const FCameraPoseKey& PoseKey : Shot.Keys)
		{
			const FFrameNumber KeyFrame = TickRes.AsFrameNumber(PoseKey.TimeSeconds);
			const FRotator AimRot = AimAtTarget(PoseKey.Location, PoseKey.LookAt);

			double UnwrappedRoll = AimRot.Roll;
			double UnwrappedPitch = AimRot.Pitch;
			double UnwrappedYaw = AimRot.Yaw;
			if (bHasPrevRot)
			{
				// Unwrap Euler angles across consecutive keys so interpolation takes the shortest arc across +/-180 deg.
				UnwrappedRoll = PrevRoll + FMath::FindDeltaAngleDegrees(PrevRoll, AimRot.Roll);
				UnwrappedPitch = PrevPitch + FMath::FindDeltaAngleDegrees(PrevPitch, AimRot.Pitch);
				UnwrappedYaw = PrevYaw + FMath::FindDeltaAngleDegrees(PrevYaw, AimRot.Yaw);
			}
			PrevRoll = UnwrappedRoll;
			PrevPitch = UnwrappedPitch;
			PrevYaw = UnwrappedYaw;
			bHasPrevRot = true;

			Channels[0]->AddCubicKey(KeyFrame, PoseKey.Location.X);
			Channels[1]->AddCubicKey(KeyFrame, PoseKey.Location.Y);
			Channels[2]->AddCubicKey(KeyFrame, PoseKey.Location.Z);
			// UMovieScene3DTransformSection Rotation[0..2] = (Roll, Pitch, Yaw)
			Channels[3]->AddCubicKey(KeyFrame, UnwrappedRoll);
			Channels[4]->AddCubicKey(KeyFrame, UnwrappedPitch);
			Channels[5]->AddCubicKey(KeyFrame, UnwrappedYaw);
			Channels[6]->AddCubicKey(KeyFrame, 1.0);
			Channels[7]->AddCubicKey(KeyFrame, 1.0);
			Channels[8]->AddCubicKey(KeyFrame, 1.0);
		}
		for (int32 ChanIdx = 0; ChanIdx < 9; ++ChanIdx)
		{
			Channels[ChanIdx]->AutoSetTangents();
		}

		const FFrameNumber CutStart = TickRes.AsFrameNumber(Shot.StartSeconds);
		const FFrameNumber CutEnd = TickRes.AsFrameNumber(Shot.EndSeconds);
		if (UMovieSceneCameraCutSection* CutSection = CutTrack->AddNewCameraCut(
			UE::MovieScene::FRelativeObjectBindingID(CamGuid),
			CutStart))
		{
			CutSection->SetRange(TRange<FFrameNumber>(CutStart, CutEnd));
		}
	}

	MovieScene->MarkPackageDirty();
	InSequence->MarkPackageDirty();
	return true;
#else
	(void)InSequence;
	(void)InProfile;
	return false;
#endif
}

ULevelSequence* UBattleSequenceSeedLibrary::CreateOrUpdateAscendSequenceAsset(
	const FString& InPackagePath,
	const FString& InAssetName,
	EBattleAscendCameraProfile InProfile)
{
#if WITH_EDITOR
	if (InPackagePath.IsEmpty() || InAssetName.IsEmpty())
	{
		return nullptr;
	}

	const FString FullPackageName = InPackagePath / InAssetName;
	const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *FullPackageName, *InAssetName);

	ULevelSequence* Sequence = nullptr;
	bool bCreatedNew = false;
	if (FPackageName::DoesPackageExist(FullPackageName))
	{
		Sequence = LoadObject<ULevelSequence>(nullptr, *ObjectPath);
	}
	if (!Sequence)
	{
		UPackage* Package = CreatePackage(*FullPackageName);
		if (!Package)
		{
			return nullptr;
		}
		Package->FullyLoad();
		Sequence = NewObject<ULevelSequence>(Package, *InAssetName, RF_Public | RF_Standalone | RF_Transactional);
		bCreatedNew = (Sequence != nullptr);
	}
	if (!Sequence || !PopulateAscendLevelSequence(Sequence, InProfile))
	{
		return nullptr;
	}
	if (bCreatedNew)
	{
		FAssetRegistryModule::AssetCreated(Sequence);
	}
	return Sequence;
#else
	(void)InPackagePath;
	(void)InAssetName;
	(void)InProfile;
	return nullptr;
#endif
}

bool UBattleSequenceSeedLibrary::EvaluateShotCameraTransform(
	const ULevelSequence* InSequence,
	double InTimeSeconds,
	FTransform& OutTransform)
{
	if (!InSequence || !InSequence->GetMovieScene())
	{
		return false;
	}

	const UMovieScene* MovieScene = InSequence->GetMovieScene();
	const UMovieSceneTrack* CutTrack = MovieScene->GetCameraCutTrack();
	if (!CutTrack)
	{
		return false;
	}

	const FFrameRate TickRes = MovieScene->GetTickResolution();
	const FFrameTime EvalTime = TickRes.AsFrameTime(InTimeSeconds);
	const FFrameNumber EvalFrame = EvalTime.FloorToFrame();

	FGuid ActiveCamGuid;
	for (UMovieSceneSection* Sec : CutTrack->GetAllSections())
	{
		const UMovieSceneCameraCutSection* CutSec = Cast<UMovieSceneCameraCutSection>(Sec);
		if (CutSec && CutSec->GetRange().Contains(EvalFrame))
		{
			ActiveCamGuid = CutSec->GetCameraBindingID().GetGuid();
			break;
		}
	}
	if (!ActiveCamGuid.IsValid())
	{
		return false;
	}

	const UMovieScene3DTransformTrack* TransformTrack = MovieScene->FindTrack<UMovieScene3DTransformTrack>(ActiveCamGuid);
	if (!TransformTrack || TransformTrack->GetAllSections().Num() == 0)
	{
		return false;
	}

	UMovieScene3DTransformSection* TransformSec = Cast<UMovieScene3DTransformSection>(TransformTrack->GetAllSections()[0]);
	if (!TransformSec)
	{
		return false;
	}

	TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSec->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
	if (Channels.Num() < 6)
	{
		return false;
	}

	double Values[6] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	for (int32 Idx = 0; Idx < 6; ++Idx)
	{
		if (!Channels[Idx]->Evaluate(EvalTime, Values[Idx]))
		{
			return false;
		}
	}

	const FVector Pos(Values[0], Values[1], Values[2]);
	const FRotator Rot(Values[4], Values[5], Values[3]); // FRotator(InPitch, InYaw, InRoll)
	OutTransform = FTransform(Rot, Pos, FVector::OneVector);
	return true;
}
