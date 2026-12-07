#include "Audio/BattleAudioPlayer.h"
#include "Components/AudioComponent.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Settings/AscendantUserSettings.h"

void UBattleAudioPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	Shutdown();
	CachedWorld = InWorld;
	Planner.Reset();
	CurrentMusicMix = FBattleMusicMix();
	TriggeredCueCounts.Reset();
	LastPitchMultiplier = 1.0f;
	CombatantOverrides.Reset();

	RefreshFromUserSettings();

	if (InEncounter)
	{
		ActiveTheme = InEncounter->ResolveJuiceTheme();
		if (ActiveTheme)
		{
			ActiveTheme->PreloadAll();
			for (const TPair<EBattleSoundCue, TSoftObjectPtr<USoundBase>>& Pair : ActiveTheme->Sounds)
			{
				if (USoundBase* Sound = ActiveTheme->ResolveSound(Pair.Key))
				{
					PreloadedSounds.AddUnique(Sound);
				}
			}
			if (USoundBase* Sound = ActiveTheme->ResolveMusicBase())
			{
				PreloadedSounds.AddUnique(Sound);
			}
			if (USoundBase* Sound = ActiveTheme->ResolveMusicStrike())
			{
				PreloadedSounds.AddUnique(Sound);
			}
			if (USoundBase* Sound = ActiveTheme->ResolveMusicAscended())
			{
				PreloadedSounds.AddUnique(Sound);
			}
		}

		for (const UCombatantDefinition* HeroDef : InEncounter->Party)
		{
			if (HeroDef)
			{
				HeroDef->JuiceOverrides.Preload();
				if (USoundBase* OverrideSound = HeroDef->JuiceOverrides.ResolveAttackImpactSound())
				{
					PreloadedSounds.AddUnique(OverrideSound);
				}
				CombatantOverrides.Add(HeroDef->JuiceOverrides);
			}
		}
		for (const UEnemyDefinition* EnemyDef : InEncounter->Enemies)
		{
			if (EnemyDef)
			{
				EnemyDef->JuiceOverrides.Preload();
				if (USoundBase* OverrideSound = EnemyDef->JuiceOverrides.ResolveAttackImpactSound())
				{
					PreloadedSounds.AddUnique(OverrideSound);
				}
				CombatantOverrides.Add(EnemyDef->JuiceOverrides);
			}
		}
	}

	StartMusicStemsIfAvailable();
}

void UBattleAudioPlayer::Shutdown()
{
	StopActiveStinger();
	StopMusicStems();
	ActiveTheme = nullptr;
	PreloadedSounds.Reset();
	CombatantOverrides.Reset();
	Planner.Reset();
	CurrentMusicMix = FBattleMusicMix();
}

void UBattleAudioPlayer::SetUserAudioSettings(int32 InMusicVolumePercent, int32 InSfxVolumePercent, bool bInAudioBeatGuide)
{
	MusicVolumePercent = FMath::Clamp(InMusicVolumePercent, 0, 100);
	SfxVolumePercent = FMath::Clamp(InSfxVolumePercent, 0, 100);
	bAudioBeatGuide = bInAudioBeatGuide;
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::RefreshFromUserSettings()
{
	if (const UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
	{
		SetUserAudioSettings(
			Settings->GetMusicVolumePercent(),
			Settings->GetSfxVolumePercent(),
			Settings->IsAudioBeatGuideEnabled());
	}
}

bool UBattleAudioPlayer::CanPlayHardwareAudio() const
{
	const UWorld* World = CachedWorld.Get();
	return FApp::CanEverRenderAudio()
		&& GEngine != nullptr
		&& GEngine->UseSound()
		&& World != nullptr
		&& World->GetAudioDeviceRaw() != nullptr;
}

USoundBase* UBattleAudioPlayer::ResolveSoundForRequest(const FBattleSoundRequest& InRequest) const
{
	if (InRequest.bAllowAttackOverride && CombatantOverrides.IsValidIndex(InRequest.SourceCombatant))
	{
		if (USoundBase* OverrideSound = CombatantOverrides[InRequest.SourceCombatant].ResolveAttackImpactSound())
		{
			return OverrideSound;
		}
	}
	return ActiveTheme ? ActiveTheme->ResolveSound(InRequest.Cue) : nullptr;
}

void UBattleAudioPlayer::DispatchRequests(const TArray<FBattleSoundRequest>& InRequests)
{
	const float UserSfxGain = static_cast<float>(SfxVolumePercent) / 100.0f;
	UWorld* World = CachedWorld.Get();
	const bool bCanPlay = CanPlayHardwareAudio();

	for (const FBattleSoundRequest& Request : InRequests)
	{
		TriggeredCueCounts.FindOrAdd(Request.Cue) += 1;
		LastPitchMultiplier = Request.PitchMultiplier;

		if (!bCanPlay || UserSfxGain <= 0.0f)
		{
			continue;
		}

		USoundBase* Sound = ResolveSoundForRequest(Request);
		if (!Sound)
		{
			continue;
		}

		const float FinalVolume = FMath::Max(0.01f, Request.VolumeMultiplier * UserSfxGain);
		if (Request.Cue == EBattleSoundCue::VictoryStinger || Request.Cue == EBattleSoundCue::DefeatStinger)
		{
			StopActiveStinger();
			if (UAudioComponent* Comp = UGameplayStatics::CreateSound2D(
				World,
				Sound,
				FinalVolume,
				FMath::Max(0.1f, Request.PitchMultiplier),
				0.0f,
				nullptr,
				false,
				/*bAutoDestroy=*/true))
			{
				Comp->bAllowSpatialization = false;
				ActiveStingerComp = Comp;
				Comp->Play(0.0f);
			}
			continue;
		}

		UGameplayStatics::PlaySound2D(
			World,
			Sound,
			FinalVolume,
			FMath::Max(0.1f, Request.PitchMultiplier),
			0.0f,
			nullptr,
			nullptr,
			Request.bIsUISound);
	}
}

void UBattleAudioPlayer::HandleBattleEvent(const FBattleEvent& InEvent, const FBattleSimulation& InSim)
{
	ScratchRequests.Reset();
	Planner.PlanForEvent(InEvent, InSim, ScratchRequests);
	DispatchRequests(ScratchRequests);
}

void UBattleAudioPlayer::TickStrikeAudio(const FBattleFlow& InFlow, double InNowSeconds)
{
	if (InFlow.GetState() != EBattleFlowState::Striking)
	{
		return;
	}

	const FBattleSimulation& Sim = InFlow.GetSimulation();
	const double DisplayTime = InFlow.GetStrikeElapsed(InNowSeconds);
	const bool bAutoStrike = Sim.GetSettings().bAutoStrike;

	ScratchRequests.Reset();
	if (const FChainStrikeRun* ChainRun = Sim.GetActiveChainRun())
	{
		Planner.TickChainStrike(*ChainRun, DisplayTime, bAudioBeatGuide, bAutoStrike, ScratchRequests);
	}
	else if (const FAscendedStrikeRun* DialRun = Sim.GetActiveDialRun())
	{
		Planner.TickDialStrike(*DialRun, DisplayTime, bAudioBeatGuide, bAutoStrike, ScratchRequests);
	}
	DispatchRequests(ScratchRequests);
}

void UBattleAudioPlayer::TickMusic(float InDeltaSeconds, EBattleFlowState InFlowState, const FBattleSimulation& InSim)
{
	const FBattleMusicMix TargetMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(InFlowState, InSim);
	CurrentMusicMix = FBattleAudioCuePlanner::StepMusicMix(CurrentMusicMix, TargetMix, InDeltaSeconds);
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::PlayUICue(EBattleSoundCue InCue)
{
	FBattleSoundRequest Req;
	Req.Cue = InCue;
	Req.VolumeMultiplier = 0.85f;
	Req.PitchMultiplier = 1.0f;
	Req.bIsUISound = true;

	ScratchRequests.Reset();
	ScratchRequests.Add(Req);
	DispatchRequests(ScratchRequests);
}

int32 UBattleAudioPlayer::GetTriggeredCueCount(EBattleSoundCue InCue) const
{
	const int32* Found = TriggeredCueCounts.Find(InCue);
	return Found ? *Found : 0;
}

void UBattleAudioPlayer::StartMusicStemsIfAvailable()
{
	if (!CanPlayHardwareAudio() || !ActiveTheme)
	{
		return;
	}

	UWorld* World = CachedWorld.Get();
	auto CreateStem = [World](USoundBase* StemSound) -> UAudioComponent*
	{
		if (!StemSound || !World)
		{
			return nullptr;
		}
		UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, StemSound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (Comp)
		{
			Comp->bAllowSpatialization = false;
			Comp->bAutoDestroy = false;
			Comp->SetVolumeMultiplier(0.0f);
		}
		return Comp;
	};

	BaseStemComp = CreateStem(ActiveTheme->ResolveMusicBase());
	StrikeStemComp = CreateStem(ActiveTheme->ResolveMusicStrike());
	AscendedStemComp = CreateStem(ActiveTheme->ResolveMusicAscended());

	// Start all created stems back-to-back at sample 0 so bars stay phase-locked.
	if (BaseStemComp)
	{
		BaseStemComp->Play(0.0f);
	}
	if (StrikeStemComp)
	{
		StrikeStemComp->Play(0.0f);
	}
	if (AscendedStemComp)
	{
		AscendedStemComp->Play(0.0f);
	}
	ApplyMusicStemVolumes();
}

void UBattleAudioPlayer::StopMusicStems()
{
	auto StopAndClear = [](TObjectPtr<UAudioComponent>& Comp)
	{
		if (IsValid(Comp))
		{
			Comp->Stop();
			Comp->DestroyComponent();
		}
		Comp = nullptr;
	};

	StopAndClear(BaseStemComp);
	StopAndClear(StrikeStemComp);
	StopAndClear(AscendedStemComp);
}

void UBattleAudioPlayer::StopActiveStinger()
{
	if (IsValid(ActiveStingerComp))
	{
		ActiveStingerComp->Stop();
		ActiveStingerComp->DestroyComponent();
	}
	ActiveStingerComp = nullptr;
}

void UBattleAudioPlayer::ApplyMusicStemVolumes()
{
	const float UserMusicGain = static_cast<float>(MusicVolumePercent) / 100.0f;
	if (IsValid(BaseStemComp))
	{
		BaseStemComp->SetVolumeMultiplier(CurrentMusicMix.Base * UserMusicGain);
	}
	if (IsValid(StrikeStemComp))
	{
		StrikeStemComp->SetVolumeMultiplier(CurrentMusicMix.Strike * UserMusicGain);
	}
	if (IsValid(AscendedStemComp))
	{
		AscendedStemComp->SetVolumeMultiplier(CurrentMusicMix.Ascended * UserMusicGain);
	}
}
