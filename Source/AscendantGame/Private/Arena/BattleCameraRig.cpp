#include "Arena/BattleCameraRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Math/RandomStream.h"
#include "Math/RotationMatrix.h"

namespace
{
	FVector HorizontalDirectionOrDefault(const FVector& From, const FVector& To, const FVector& Fallback)
	{
		FVector Delta = To - From;
		Delta.Z = 0.0;
		return Delta.GetSafeNormal(UE_SMALL_NUMBER, Fallback);
	}
}

FTransform FBattleShotMath::ComputeShot(EBattleShot Shot, const FVector& ArenaCenter, const FVector& Subject, const FVector& Other)
{
	FVector CameraLocation = ArenaCenter + FVector(-60.0, 1180.0, 460.0);
	FVector LookTarget = ArenaCenter + FVector(0.0, 0.0, 110.0);

	const FVector ToOther = HorizontalDirectionOrDefault(Subject, Other, FVector(1.0, 0.0, 0.0));

	switch (Shot)
	{
	case EBattleShot::Overview:
		CameraLocation = ArenaCenter + FVector(-60.0, 1180.0, 460.0);
		LookTarget = ArenaCenter + FVector(0.0, 0.0, 110.0);
		break;

	case EBattleShot::ActorFocus:
		CameraLocation = Subject - ToOther * 220.0 + FVector(0.0, 420.0, 110.0);
		LookTarget = FMath::Lerp(Subject, Other, 0.12f);
		break;

	case EBattleShot::StrikeCloseUp:
		CameraLocation = Subject - ToOther * 260.0 + FVector(0.0, 150.0, 85.0);
		LookTarget = FMath::Lerp(Subject, Other, 0.25f);
		break;

	case EBattleShot::TargetFocus:
		CameraLocation = Subject - ToOther * 280.0 + FVector(0.0, 260.0, 95.0);
		LookTarget = FMath::Lerp(Subject, Other, 0.12f);
		break;

	case EBattleShot::Victory:
		CameraLocation = Subject + FVector(320.0, 340.0, 75.0);
		LookTarget = Subject;
		break;
	}

	CameraLocation.Z = FMath::Max(CameraLocation.Z, ArenaCenter.Z + 160.0);

	const FVector AimDirection = (LookTarget - CameraLocation).GetSafeNormal(UE_SMALL_NUMBER, FVector(0.0, -1.0, 0.0));
	const FQuat CameraRotation = FRotationMatrix::MakeFromXZ(AimDirection, FVector::UpVector).ToQuat();
	return FTransform(CameraRotation, CameraLocation, FVector::OneVector);
}

float FBattleShotMath::SmoothingAlpha(float DeltaSeconds, float HalfLife)
{
	if (HalfLife <= 0.0f)
	{
		return 1.0f;
	}
	if (DeltaSeconds <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(1.0f - FMath::Pow(0.5f, DeltaSeconds / HalfLife), 0.0f, 1.0f);
}

FVector FBattleShotMath::ShakeOffset(float Time, float Duration, float Amplitude, int32 Seed)
{
	if (Duration <= 0.0f || Amplitude <= 0.0f || Time < 0.0f || Time >= Duration)
	{
		return FVector::ZeroVector;
	}

	FRandomStream Stream(Seed);
	const float PhaseX = Stream.FRandRange(0.0f, UE_TWO_PI);
	const float PhaseY = Stream.FRandRange(0.0f, UE_TWO_PI);
	const float PhaseZ = Stream.FRandRange(0.0f, UE_TWO_PI);

	const float Decay = 1.0f - (Time / Duration);
	const FVector Raw(
		FMath::Sin(Time * 43.0f + PhaseX),
		FMath::Sin(Time * 57.0f + PhaseY),
		FMath::Sin(Time * 31.0f + PhaseZ) * 0.6f);
	return Raw.GetClampedToMaxSize(1.0) * static_cast<double>(Amplitude * Decay);
}

ABattleCameraRig::ABattleCameraRig()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SceneRoot);
	Camera->FieldOfView = 65.0f;

	TargetTransform = FBattleShotMath::ComputeShot(EBattleShot::Overview, ArenaCenter, ArenaCenter, ArenaCenter);
	BaseTransform = TargetTransform;
}

void ABattleCameraRig::SetArenaCenter(const FVector& InCenter)
{
	ArenaCenter = InCenter;
}

void ABattleCameraRig::SetShot(EBattleShot Shot, const FVector& Subject, const FVector& Other, float BlendHalfLife)
{
	CurrentShot = Shot;
	CurrentHalfLife = BlendHalfLife;
	TargetTransform = FBattleShotMath::ComputeShot(Shot, ArenaCenter, Subject, Other);
}

void ABattleCameraRig::SnapToShot()
{
	BaseTransform = TargetTransform;
	ShakeAmplitude = 0.0f;
	ShakeDuration = 0.0f;
	ShakeElapsed = 0.0f;
	if (Camera)
	{
		Camera->SetRelativeLocation(FVector::ZeroVector);
	}
	SetActorTransform(BaseTransform);
}

void ABattleCameraRig::AddShake(float Amplitude, float Duration)
{
	if (Amplitude <= 0.0f || Duration <= 0.0f)
	{
		return;
	}
	if (ShakeElapsed >= ShakeDuration || Amplitude >= ShakeAmplitude)
	{
		ShakeAmplitude = Amplitude;
		ShakeDuration = Duration;
		ShakeElapsed = 0.0f;
		++ShakeSeed;
	}
}

EBattleShot ABattleCameraRig::GetShot() const
{
	return CurrentShot;
}

UCameraComponent* ABattleCameraRig::GetCamera() const
{
	return Camera;
}

void ABattleCameraRig::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Alpha = FBattleShotMath::SmoothingAlpha(DeltaSeconds, CurrentHalfLife);
	const FVector BlendedLocation = FMath::Lerp(BaseTransform.GetLocation(), TargetTransform.GetLocation(), Alpha);
	const FQuat BlendedRotation = FQuat::Slerp(BaseTransform.GetRotation(), TargetTransform.GetRotation(), Alpha).GetNormalized();
	BaseTransform = FTransform(BlendedRotation, BlendedLocation, FVector::OneVector);
	SetActorTransform(BaseTransform);

	if (Camera)
	{
		if (ShakeElapsed < ShakeDuration)
		{
			const FVector LocalShake = FBattleShotMath::ShakeOffset(ShakeElapsed, ShakeDuration, ShakeAmplitude, ShakeSeed);
			Camera->SetRelativeLocation(LocalShake);
			ShakeElapsed += DeltaSeconds;
		}
		else
		{
			Camera->SetRelativeLocation(FVector::ZeroVector);
		}
	}
}
