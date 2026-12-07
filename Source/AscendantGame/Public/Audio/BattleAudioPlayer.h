#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Audio/BattleAudioCuePlanner.h"
#include "BattleAudioPlayer.generated.h"

class UAudioComponent;
class UBattleEncounterDefinition;
class UWorld;

UCLASS()
class ASCENDANTGAME_API UBattleAudioPlayer : public UObject
{
	GENERATED_BODY()

public:
	void InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter);
	void Shutdown();

	void SetUserAudioSettings(int32 InMusicVolumePercent, int32 InSfxVolumePercent, bool bInAudioBeatGuide);
	void RefreshFromUserSettings();

	void HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim);
	void TickStrikeAudio(const FBattleFlow& InFlow, double InNowSeconds);
	void TickMusic(float InDeltaSeconds, EBattleFlowState InFlowState, const FBattleSimulation& InSim);
	void PlayUICue(EBattleSoundCue InCue);

	int32 GetTriggeredCueCount(EBattleSoundCue InCue) const;
	int32 GetPreloadedSoundCount() const { return PreloadedSounds.Num(); }
	float GetLastPitchMultiplier() const { return LastPitchMultiplier; }
	FBattleMusicMix GetCurrentMusicMix() const { return CurrentMusicMix; }
	int32 GetMusicVolumePercent() const { return MusicVolumePercent; }
	int32 GetSfxVolumePercent() const { return SfxVolumePercent; }
	bool IsAudioBeatGuideEnabled() const { return bAudioBeatGuide; }

private:
	bool CanPlayHardwareAudio() const;
	USoundBase* ResolveSoundForRequest(const FBattleSoundRequest& InRequest) const;
	void DispatchRequests(const TArray<FBattleSoundRequest>& InRequests);
	void StartMusicStemsIfAvailable();
	void StopMusicStems();
	void StopActiveStinger();
	void ApplyMusicStemVolumes();

	TWeakObjectPtr<UWorld> CachedWorld;

	UPROPERTY(Transient)
	TObjectPtr<UBattleJuiceTheme> ActiveTheme;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> PreloadedSounds;

	TArray<FCombatantJuiceOverrides> CombatantOverrides;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BaseStemComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StrikeStemComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AscendedStemComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveStingerComp;

	FBattleAudioCuePlanner Planner;
	FBattleMusicMix CurrentMusicMix;
	TArray<FBattleSoundRequest> ScratchRequests;
	TMap<EBattleSoundCue, int32> TriggeredCueCounts;

	int32 MusicVolumePercent = 70;
	int32 SfxVolumePercent = 85;
	bool bAudioBeatGuide = true;
	float LastPitchMultiplier = 1.0f;
};
