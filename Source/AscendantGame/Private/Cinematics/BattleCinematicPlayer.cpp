#include "Cinematics/BattleCinematicPlayer.h"
#include "Arena/BattleCameraRig.h"
#include "Battle/BattleDirector.h"
#include "Cinematics/BattleCinematicPlanner.h"
#include "Components/PointLightComponent.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "Settings/AscendantUserSettings.h"

void UBattleCinematicPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	Shutdown();
	CachedWorld = InWorld;
	CachedEncounter = InEncounter;
	PreloadedSequences.Reset();

	if (!InEncounter)
	{
		return;
	}

	if (UBattleJuiceTheme* Juice = InEncounter->ResolveJuiceTheme())
	{
		if (ULevelSequence* DefaultSeq = Juice->ResolveDefaultAscendSequence())
		{
			PreloadedSequences.AddUnique(DefaultSeq);
		}
	}

	for (const TObjectPtr<UCombatantDefinition>& HeroDef : InEncounter->Party)
	{
		if (HeroDef)
		{
			if (ULevelSequence* HeroSeq = HeroDef->ResolveAscendSequence())
			{
				PreloadedSequences.AddUnique(HeroSeq);
			}
		}
	}
}

ULevelSequence* UBattleCinematicPlayer::ResolveAscendSequenceForHero(int32 InHeroCombatantIndex) const
{
	const UBattleEncounterDefinition* Encounter = CachedEncounter.Get();
	if (!Encounter)
	{
		return nullptr;
	}

	if (Encounter->Party.IsValidIndex(InHeroCombatantIndex) && Encounter->Party[InHeroCombatantIndex])
	{
		if (ULevelSequence* HeroOverride = Encounter->Party[InHeroCombatantIndex]->ResolveAscendSequence())
		{
			return HeroOverride;
		}
	}

	if (UBattleJuiceTheme* Juice = Encounter->ResolveJuiceTheme())
	{
		return Juice->ResolveDefaultAscendSequence();
	}
	return nullptr;
}

bool UBattleCinematicPlayer::StartAscendCinematic(
	ABattleDirector& InDirector,
	int32 InHeroCombatantIndex,
	const FTransform& InHeroSlotTransform,
	const FLinearColor& InHeroTint)
{
	FinishCinematicInternal(false);

	UWorld* World = InDirector.GetWorld();
	if (!World)
	{
		return false;
	}

	ULevelSequence* Sequence = ResolveAscendSequenceForHero(InHeroCombatantIndex);
	float SeqDuration = 2.60f;
	if (Sequence && Sequence->GetMovieScene())
	{
		const UMovieScene* MS = Sequence->GetMovieScene();
		SeqDuration = static_cast<float>(MS->GetTickResolution().AsSeconds(MS->GetPlaybackRange().Size<FFrameNumber>()));
	}

	EAscendCinematicMode Mode = EAscendCinematicMode::Full;
	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		Mode = UserSettings->GetAscendCinematicMode();
	}

	FBattleCinematicContext Context;
	Context.Mode = Mode;
	Context.bAutoPlay = InDirector.bAutoPlay;
	Context.bAllowCinematicsInAutoPlay = InDirector.bAllowCinematicsInAutoPlay;
	Context.bHasSequenceAsset = (Sequence != nullptr);
	Context.SequenceDurationSeconds = SeqDuration;
	Context.FallbackPacingSeconds = InDirector.Pacing.Ascended;
	Context.HeroSlotTransform = InHeroSlotTransform;
	Context.HeroTint = InHeroTint;

	const FBattleCinematicPlan Plan = FBattleCinematicPlanner::PlanAscendCinematic(Context);
	ActiveDirector = &InDirector;
	ActiveTransformOrigin = Plan.TransformOrigin;
	ElapsedSeconds = 0.0f;
	ExpectedDurationSeconds = Plan.HoldDurationSeconds;

	if (!Plan.bShouldPlaySequence || !Sequence)
	{
		if (Plan.HoldDurationSeconds > 0.0f)
		{
			ActiveHoldId = InDirector.AcquirePresentationHold();
			bCinematicActive = false;
			// Non-sequence fallback hold ticks down via ExpectedDurationSeconds without entering letterbox/skip state.
		}
		else
		{
			InDirector.NotifyAscendPresentationFinished();
		}
		return false;
	}

	ActiveHoldId = InDirector.AcquirePresentationHold();

	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bAutoPlay = false;
	PlaybackSettings.PlayRate = Plan.PlayRate;
	PlaybackSettings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	PlaybackSettings.bDisableCameraCuts = false;

	ALevelSequenceActor* SpawnedSeqActor = nullptr;
	ULevelSequencePlayer* CreatedPlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
		World,
		Sequence,
		PlaybackSettings,
		SpawnedSeqActor);

	if (!CreatedPlayer || !SpawnedSeqActor)
	{
		if (ActiveHoldId != INDEX_NONE)
		{
			InDirector.ReleasePresentationHold(ActiveHoldId);
			ActiveHoldId = INDEX_NONE;
		}
		return false;
	}

	SpawnedSeqActor->bOverrideInstanceData = true;
	if (UDefaultLevelSequenceInstanceData* InstanceData = Cast<UDefaultLevelSequenceInstanceData>(SpawnedSeqActor->DefaultInstanceData))
	{
		InstanceData->TransformOrigin = Plan.TransformOrigin;
	}

	// Spawn transient hero-tinted Lumen key light illuminating the ascending warrior
	FActorSpawnParameters LightSpawnParams;
	LightSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector LightWorldLoc = Plan.TransformOrigin.TransformPosition(FVector(135.0, 65.0, 145.0));
	if (AActor* KeyLightHost = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(LightWorldLoc), LightSpawnParams))
	{
		UPointLightComponent* KeyLight = NewObject<UPointLightComponent>(KeyLightHost, TEXT("AscendKeyLight"));
		KeyLightHost->SetRootComponent(KeyLight);
		KeyLight->SetMobility(EComponentMobility::Movable);
		KeyLight->SetWorldLocation(LightWorldLoc);
		KeyLight->SetIntensity(6800.0f);
		KeyLight->SetAttenuationRadius(720.0f);
		KeyLight->SetLightColor(Plan.KeyLightColor);
		KeyLight->SetCastShadows(false);
		KeyLight->RegisterComponent();
		ActiveKeyLightActor = KeyLightHost;
	}

	ActiveSequence = Sequence;
	ActiveSequenceActor = SpawnedSeqActor;
	ActiveSequencePlayer = CreatedPlayer;
	bCinematicActive = true;

	CreatedPlayer->OnNativeFinished.BindUObject(this, &UBattleCinematicPlayer::SkipActiveCinematic);
	CreatedPlayer->SetPlayRate(Plan.PlayRate);
	CreatedPlayer->Play();

	OnCinematicStateChanged.Broadcast(true);
	return true;
}

void UBattleCinematicPlayer::TickCinematic(float InUndilatedDeltaSeconds)
{
	if (InUndilatedDeltaSeconds <= 0.0f || (ActiveHoldId == INDEX_NONE && !bCinematicActive))
	{
		return;
	}

	ElapsedSeconds += InUndilatedDeltaSeconds;
	const float SafetyAllowance = bCinematicActive ? 0.25f : 0.0f;
	if (ElapsedSeconds >= (ExpectedDurationSeconds + SafetyAllowance))
	{
		FinishCinematicInternal(bCinematicActive);
	}
}

void UBattleCinematicPlayer::SkipActiveCinematic()
{
	if (!bCinematicActive && ActiveHoldId == INDEX_NONE)
	{
		return;
	}
	FinishCinematicInternal(true);
}

void UBattleCinematicPlayer::Shutdown()
{
	FinishCinematicInternal(false);
	PreloadedSequences.Reset();
	CachedWorld.Reset();
	CachedEncounter.Reset();
}

void UBattleCinematicPlayer::FinishCinematicInternal(bool bRestoreViewTarget)
{
	const bool bWasActive = bCinematicActive;
	bCinematicActive = false;

	if (IsValid(ActiveSequencePlayer))
	{
		ActiveSequencePlayer->OnNativeFinished.Unbind();
		if (ActiveSequencePlayer->IsPlaying())
		{
			ActiveSequencePlayer->Stop();
		}
		ActiveSequencePlayer->RestoreState();
	}
	ActiveSequencePlayer = nullptr;

	if (IsValid(ActiveSequenceActor))
	{
		ActiveSequenceActor->Destroy();
	}
	ActiveSequenceActor = nullptr;
	ActiveSequence = nullptr;

	if (IsValid(ActiveKeyLightActor))
	{
		ActiveKeyLightActor->Destroy();
	}
	ActiveKeyLightActor = nullptr;

	ABattleDirector* Director = ActiveDirector.Get();
	if (bRestoreViewTarget && Director && Director->GetWorld())
	{
		if (ABattleCameraRig* CameraRig = Director->GetCameraRig())
		{
			if (APlayerController* PC = Director->GetWorld()->GetFirstPlayerController())
			{
				PC->SetViewTarget(CameraRig);
			}
		}
	}

	if (ActiveHoldId != INDEX_NONE)
	{
		const int32 HoldToRelease = ActiveHoldId;
		ActiveHoldId = INDEX_NONE;
		if (Director)
		{
			Director->ReleasePresentationHold(HoldToRelease);
			Director->NotifyAscendPresentationFinished();
		}
	}

	ElapsedSeconds = 0.0f;
	ExpectedDurationSeconds = 0.0f;
	ActiveDirector.Reset();

	if (bWasActive)
	{
		OnCinematicStateChanged.Broadcast(false);
	}
}
