#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BattleSequenceSeedLibrary.generated.h"

class ULevelSequence;

UENUM(BlueprintType)
enum class EBattleAscendCameraProfile : uint8
{
	Default,
	Rhen,
	Iselle,
	Brannoc
};

UCLASS()
class ASCENDANTGAME_API UBattleSequenceSeedLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr double SequenceLengthSeconds = 2.60;

	/** Populates InSequence with a 3-shot hero-origin-relative Ascension camera choreography. */
	UFUNCTION(BlueprintCallable, Category="Cinematics")
	static bool PopulateAscendLevelSequence(ULevelSequence* InSequence, EBattleAscendCameraProfile InProfile);

	/** Editor asset helper for Content/Python/seed_battle_content.py. Returns nullptr outside WITH_EDITOR. */
	UFUNCTION(BlueprintCallable, Category="Cinematics")
	static ULevelSequence* CreateOrUpdateAscendSequenceAsset(
		const FString& InPackagePath,
		const FString& InAssetName,
		EBattleAscendCameraProfile InProfile);

	/** Evaluates the active camera-cut 3D transform at InTimeSeconds (hero-local TransformOrigin space). */
	static bool EvaluateShotCameraTransform(const ULevelSequence* InSequence, double InTimeSeconds, FTransform& OutTransform);
};
