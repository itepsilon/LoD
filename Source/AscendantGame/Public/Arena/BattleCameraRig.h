#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleCameraRig.generated.h"

class USceneComponent;
class UCameraComponent;

UENUM()
enum class EBattleShot : uint8
{
	Overview,
	ActorFocus,
	StrikeCloseUp,
	TargetFocus,
	Victory
};

struct ASCENDANTGAME_API FBattleShotMath
{
	/** Subject = main actor, Other = counterpart (target/attacker) used for framing direction. Party is on -X. */
	static FTransform ComputeShot(EBattleShot Shot, const FVector& ArenaCenter, const FVector& Subject, const FVector& Other);

	/** Frame-rate independent smoothing: 1 - 0.5^(DeltaSeconds / HalfLife); 1 when HalfLife <= 0. */
	static float SmoothingAlpha(float DeltaSeconds, float HalfLife);

	/** Deterministic decaying shake, |offset| <= Amplitude, zero at/after Duration. */
	static FVector ShakeOffset(float Time, float Duration, float Amplitude, int32 Seed);
};

UCLASS()
class ASCENDANTGAME_API ABattleCameraRig : public AActor
{
	GENERATED_BODY()

public:
	ABattleCameraRig();

	void SetArenaCenter(const FVector& InCenter);
	void SetShot(EBattleShot Shot, const FVector& Subject, const FVector& Other, float BlendHalfLife = 0.18f);
	void SnapToShot();
	void AddShake(float Amplitude, float Duration);

	EBattleShot GetShot() const;
	UCameraComponent* GetCamera() const;

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category="Camera")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Camera")
	TObjectPtr<UCameraComponent> Camera;

	FVector ArenaCenter = FVector::ZeroVector;
	EBattleShot CurrentShot = EBattleShot::Overview;
	FTransform BaseTransform = FTransform::Identity;
	FTransform TargetTransform = FTransform::Identity;
	float CurrentHalfLife = 0.18f;

	float ShakeAmplitude = 0.0f;
	float ShakeDuration = 0.0f;
	float ShakeElapsed = 0.0f;
	int32 ShakeSeed = 1;
};
