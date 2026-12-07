#include "Battle/BattleDirector.h"
#include "AscendantLog.h"
#include "BattleEnemyBrain.h"
#include "Arena/BattleArena.h"
#include "Arena/BattleCameraRig.h"
#include "Arena/BattleCombatantActor.h"
#include "Arena/BattleFormation.h"
#include "Audio/BattleAudioPlayer.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "Settings/AscendantUserSettings.h"
#include "VFX/BattleVfxPlayer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

ABattleDirector::ABattleDirector()
{
	PrimaryActorTick.bCanEverTick = true;
}

bool ABattleDirector::StartBattle()
{
	return StartBattleInternal(false);
}

void ABattleDirector::RestartBattle()
{
	StartBattleInternal(true);
}

bool ABattleDirector::StartBattleInternal(bool bForceFreshSeed)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogAscendant, Error, TEXT("ABattleDirector::StartBattle failed: World is null."));
		return false;
	}

	bHasCampaignVictorySummary = false;
	LastVictorySummary = FVictorySummary();

	UAscendantCampaignSubsystem* CampaignSub = bUseCampaignState ? GetCampaignSubsystem() : nullptr;
	const bool bUseSubsystemCampaign = (CampaignSub != nullptr && CampaignSub->GetCampaignDefinition() != nullptr);
	if (bUseSubsystemCampaign)
	{
		if (const UBattleEncounterDefinition* ActiveEnc = CampaignSub->GetActiveEncounterDefinition())
		{
			Encounter = const_cast<UBattleEncounterDefinition*>(ActiveEnc);
		}
	}

	if (!Encounter)
	{
		UE_LOG(LogAscendant, Error, TEXT("ABattleDirector::StartBattle failed: Encounter is null."));
		return false;
	}

	int32 ChosenSeed = 0;
	if (SeedOverride >= 0)
	{
		ChosenSeed = SeedOverride;
	}
	else if (bForceFreshSeed || Encounter->bRandomizeSeed)
	{
		ChosenSeed = FMath::RandRange(1, MAX_int32 - 1);
		if (bForceFreshSeed && ChosenSeed == LastSeed)
		{
			ChosenSeed = (ChosenSeed % (MAX_int32 - 2)) + 1;
		}
	}
	else
	{
		ChosenSeed = Encounter->Seed;
	}
	LastSeed = ChosenSeed;

	FBattleSettings Settings;
	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		Settings = UserSettings->MakeBattleSettings(ChosenSeed);
	}
	else
	{
		Settings = UAscendantUserSettings::MakeBattleSettingsFrom(0.0f, false, false, ChosenSeed);
	}
	if (bAutoPlay)
	{
		Settings.bAutoStrike = true;
	}

	FBattleSetup Setup;
	TArray<FString> Errors;
	const bool bSetupBuilt = bUseSubsystemCampaign
		? CampaignSub->BuildActiveBattleSetup(Settings, Setup, Errors)
		: FBattleSetupBuilder::Build(*Encounter, Settings, Setup, Errors);
	if (!bSetupBuilt)
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogAscendant, Error, TEXT("ABattleDirector::StartBattle setup error: %s"), *Error);
		}
		return false;
	}

	EnsureFlowBound();
	bPendingCounterAnimRetaliation = false;
	LastAscendedCombatantIndex = INDEX_NONE;
	PendingHolds.Reset();
	PendingStrikeReturn.Reset();
	Flow.SetPacing(Pacing);

	SpawnOrReuseStage();
	if (!AudioPlayer)
	{
		AudioPlayer = NewObject<UBattleAudioPlayer>(this);
	}
	if (!VfxPlayer)
	{
		VfxPlayer = NewObject<UBattleVfxPlayer>(this);
	}
	if (!CinematicPlayer)
	{
		CinematicPlayer = NewObject<UBattleCinematicPlayer>(this);
		CinematicPlayer->OnCinematicStateChanged.AddUObject(this, &ABattleDirector::HandleCinematicStateChanged);
	}
	CinematicPlayer->Shutdown();
	VfxPlayer->Shutdown(CombatantActors);

	if (Arena)
	{
		Arena->SetArenaTheme(Encounter->ResolveArenaTheme());
		Arena->SetAscensionMood(false, FLinearColor::White, /*bInSnap=*/true);
	}

	SpawnCombatantActors();
	AudioPlayer->InitializeForEncounter(World, Encounter);
	VfxPlayer->InitializeForEncounter(World, Encounter);
	CinematicPlayer->InitializeForEncounter(World, Encounter);

	TArray<FString> StartErrors;
	const ECommandResult StartResult = Flow.Begin(Setup, &StartErrors);
	if (StartResult != ECommandResult::Ok)
	{
		AudioPlayer->Shutdown();
		VfxPlayer->Shutdown(CombatantActors);
		CinematicPlayer->Shutdown();
		for (const FString& Error : StartErrors)
		{
			UE_LOG(LogAscendant, Error, TEXT("ABattleDirector::StartBattle core error: %s"), *Error);
		}
		return false;
	}

	if (CameraRig)
	{
		const FVector Center = GetArenaCenterLocation();
		CameraRig->SetArenaCenter(Center);
		CameraRig->SetShot(EBattleShot::Overview, Center, Center);
		CameraRig->SnapToShot();

		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->SetViewTarget(CameraRig);
		}
	}

	return true;
}

void ABattleDirector::EnsureFlowBound()
{
	if (bFlowBound)
	{
		return;
	}
	Flow.OnEvent.AddUObject(this, &ABattleDirector::HandleFlowEvent);
	Flow.OnStateChanged.AddUObject(this, &ABattleDirector::HandleFlowStateChanged);
	bFlowBound = true;
}

void ABattleDirector::SpawnOrReuseStage()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!IsValid(Arena))
	{
		for (TActorIterator<ABattleArena> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Arena = *It;
				break;
			}
		}
		if (!IsValid(Arena))
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			Arena = World->SpawnActor<ABattleArena>(ABattleArena::StaticClass(), FTransform::Identity, SpawnParams);
		}
	}

	if (!IsValid(CameraRig))
	{
		for (TActorIterator<ABattleCameraRig> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				CameraRig = *It;
				break;
			}
		}
		if (!IsValid(CameraRig))
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			CameraRig = World->SpawnActor<ABattleCameraRig>(ABattleCameraRig::StaticClass(), FTransform::Identity, SpawnParams);
		}
	}

	if (CameraRig && Arena)
	{
		CameraRig->SetArenaCenter(Arena->GetCenter());
	}
}

void ABattleDirector::SpawnCombatantActors()
{
	for (TObjectPtr<ABattleCombatantActor>& Existing : CombatantActors)
	{
		if (IsValid(Existing))
		{
			Existing->Destroy();
		}
	}
	CombatantActors.Reset();
	CombatantNames.Reset();

	UWorld* World = GetWorld();
	if (!World || !Encounter || !Arena)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const UAscendantCampaignSubsystem* CampaignSub = bUseCampaignState ? GetCampaignSubsystem() : nullptr;
	const UCampaignDefinition* CampaignDef = CampaignSub ? CampaignSub->GetCampaignDefinition() : nullptr;

	const int32 NumParty = Encounter->Party.Num();
	for (int32 PartyIdx = 0; PartyIdx < NumParty; ++PartyIdx)
	{
		const UCombatantDefinition* HeroDef = Encounter->Party[PartyIdx];
		if (!HeroDef)
		{
			continue;
		}
		const int32 CombatantIdx = CombatantActors.Num();
		const FTransform SlotHome = Arena->GetSlotTransform(EBattleSide::Party, PartyIdx, NumParty);
		ABattleCombatantActor* Actor = World->SpawnActor<ABattleCombatantActor>(ABattleCombatantActor::StaticClass(), SlotHome, SpawnParams);
		FCombatantVisualSpec EffectiveVisual = HeroDef->Visual;
		const FName HeroId = HeroDef->CombatantId.IsNone() ? HeroDef->GetFName() : HeroDef->CombatantId;
		if (CampaignSub && CampaignDef)
		{
			if (const FHeroProgressState* HeroState = CampaignSub->GetState().Party.FindByPredicate(
				[HeroId](const FHeroProgressState& Entry) { return Entry.HeroId == HeroId; }))
			{
				if (const UBattleGearDefinition* WeaponDef = CampaignDef->FindGearDefinition(HeroState->EquippedGear.WeaponId))
				{
					if (WeaponDef->bOverrideWeaponTint)
					{
						EffectiveVisual.WeaponTint = WeaponDef->WeaponTint;
					}
				}
			}
		}
		if (Actor)
		{
			Actor->InitializeCombatant(CombatantIdx, EBattleSide::Party, EffectiveVisual, SlotHome);
		}
		CombatantActors.Add(Actor);

		CombatantNames.Add(HeroDef->DisplayName.IsEmpty() ? FText::FromName(HeroId) : HeroDef->DisplayName);
	}

	const int32 NumEnemies = Encounter->Enemies.Num();
	for (int32 EnemyIdx = 0; EnemyIdx < NumEnemies; ++EnemyIdx)
	{
		const UEnemyDefinition* EnemyDef = Encounter->Enemies[EnemyIdx];
		if (!EnemyDef)
		{
			continue;
		}
		const int32 CombatantIdx = CombatantActors.Num();
		const FTransform SlotHome = Arena->GetSlotTransform(EBattleSide::Enemy, EnemyIdx, NumEnemies);
		ABattleCombatantActor* Actor = World->SpawnActor<ABattleCombatantActor>(ABattleCombatantActor::StaticClass(), SlotHome, SpawnParams);
		if (Actor)
		{
			Actor->InitializeCombatant(CombatantIdx, EBattleSide::Enemy, EnemyDef->Visual, SlotHome);
		}
		CombatantActors.Add(Actor);

		const FName FallbackId = EnemyDef->EnemyId.IsNone() ? EnemyDef->GetFName() : EnemyDef->EnemyId;
		CombatantNames.Add(EnemyDef->DisplayName.IsEmpty() ? FText::FromName(FallbackId) : EnemyDef->DisplayName);
	}
}

ECommandResult ABattleDirector::SubmitCommand(EBattleCommand Command, int32 TargetIndex)
{
	return Flow.SubmitCommand(Command, TargetIndex);
}

ECommandResult ABattleDirector::SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)
{
	return Flow.SubmitItemCommand(InSlotIndex, InTargetIndex);
}

ECommandResult ABattleDirector::SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex)
{
	return Flow.SubmitSpellCommand(InSpellIndex, InTargetIndex);
}

bool ABattleDirector::LaunchCampaignEncounter(int32 InEncounterIndex)
{
	UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	if (!CampaignSub || !CampaignSub->GetCampaignDefinition())
	{
		return false;
	}
	if (!CampaignSub->SetActiveEncounterIndex(InEncounterIndex))
	{
		return false;
	}
	bUseCampaignState = true;
	if (const UBattleEncounterDefinition* ActiveEnc = CampaignSub->GetActiveEncounterDefinition())
	{
		Encounter = const_cast<UBattleEncounterDefinition*>(ActiveEnc);
	}
	return StartBattle();
}

FText ABattleDirector::GetItemDisplayName(FName InItemId) const
{
	if (InItemId.IsNone())
	{
		return FText::GetEmpty();
	}
	if (const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
	{
		if (const UCampaignDefinition* CampaignDef = CampaignSub->GetCampaignDefinition())
		{
			if (const UBattleItemDefinition* ItemDef = CampaignDef->FindItemDefinition(InItemId))
			{
				if (!ItemDef->DisplayName.IsEmpty())
				{
					return ItemDef->DisplayName;
				}
			}
		}
	}
	return FText::FromName(InItemId);
}

FText ABattleDirector::GetSpellDisplayName(FName InSpellId) const
{
	if (InSpellId.IsNone())
	{
		return FText::GetEmpty();
	}
	if (const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
	{
		if (const UCampaignDefinition* CampaignDef = CampaignSub->GetCampaignDefinition())
		{
			if (const UBattleSpellDefinition* SpellDef = CampaignDef->FindAnySpellDefinition(InSpellId))
			{
				if (!SpellDef->DisplayName.IsEmpty())
				{
					return SpellDef->DisplayName;
				}
			}
		}
	}
	if (Encounter)
	{
		for (const UCombatantDefinition* HeroDef : Encounter->Party)
		{
			if (!HeroDef)
			{
				continue;
			}
			for (const UBattleSpellDefinition* SpellDef : HeroDef->Spells)
			{
				if (SpellDef && SpellDef->EffectiveId() == InSpellId && !SpellDef->DisplayName.IsEmpty())
				{
					return SpellDef->DisplayName;
				}
			}
		}
	}
	return FText::FromName(InSpellId);
}

UAscendantCampaignSubsystem* ABattleDirector::GetCampaignSubsystem() const
{
	const UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr;
}

void ABattleDirector::StrikePressed()
{
	StrikePressedAt(GetNow());
}

void ABattleDirector::StrikePressedAt(double PressSeconds)
{
	Flow.StrikePressed(PressSeconds);
}

ECommandResult ABattleDirector::ApplyAccessibility(float LatencyOffsetMs, bool bTimingAssist, bool bAutoStrike)
{
	const FBattleSettings Converted = UAscendantUserSettings::MakeBattleSettingsFrom(
		LatencyOffsetMs,
		bTimingAssist,
		bAutoPlay ? true : bAutoStrike,
		0);
	return Flow.UpdateAccessibility(Converted.InputLatencyOffset, Converted.bTimingAssist, Converted.bAutoStrike);
}

double ABattleDirector::GetNow() const
{
	if (TimeSource)
	{
		return TimeSource();
	}
	return FPlatformTime::Seconds();
}

void ABattleDirector::SetTimeSource(TFunction<double()> InTimeSource)
{
	TimeSource = MoveTemp(InTimeSource);
}

EBattleFlowState ABattleDirector::GetFlowState() const
{
	return Flow.GetState();
}

const FBattleFlow& ABattleDirector::GetFlow() const
{
	return Flow;
}

const FBattleSimulation& ABattleDirector::GetSimulation() const
{
	return Flow.GetSimulation();
}

ABattleCombatantActor* ABattleDirector::GetCombatantActor(int32 CombatantIndex) const
{
	return CombatantActors.IsValidIndex(CombatantIndex) ? CombatantActors[CombatantIndex].Get() : nullptr;
}

ABattleCameraRig* ABattleDirector::GetCameraRig() const
{
	return CameraRig;
}

bool ABattleDirector::IsCinematicActive() const
{
	return CinematicPlayer != nullptr && CinematicPlayer->IsCinematicActive();
}

void ABattleDirector::SkipActiveCinematic()
{
	if (CinematicPlayer)
	{
		CinematicPlayer->SkipActiveCinematic();
	}
}

void ABattleDirector::RefreshAudioSettings()
{
	if (AudioPlayer)
	{
		AudioPlayer->RefreshFromUserSettings();
	}
}

FText ABattleDirector::GetCombatantName(int32 CombatantIndex) const
{
	return CombatantNames.IsValidIndex(CombatantIndex) ? CombatantNames[CombatantIndex] : FText::GetEmpty();
}

int32 ABattleDirector::AcquirePresentationHold()
{
	return Flow.AcquireHold();
}

void ABattleDirector::ReleasePresentationHold(int32 HoldId)
{
	Flow.ReleaseHold(HoldId);
}

void ABattleDirector::NotifyAscendPresentationFinished()
{
	Flow.SkipCurrentEventDuration(EBattleEventType::Ascended);
}

void ABattleDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float UndilatedDelta = (GetWorld() != nullptr && GetWorld()->GetDeltaSeconds() > 0.0f)
		? GetWorld()->GetDeltaSeconds()
		: DeltaSeconds;
	if (CinematicPlayer)
	{
		CinematicPlayer->TickCinematic(UndilatedDelta);
	}

	for (int32 HoldIdx = PendingHolds.Num() - 1; HoldIdx >= 0; --HoldIdx)
	{
		PendingHolds[HoldIdx].RemainingSeconds -= DeltaSeconds;
		if (PendingHolds[HoldIdx].RemainingSeconds <= 0.0f)
		{
			ReleasePresentationHold(PendingHolds[HoldIdx].HoldId);
			PendingHolds.RemoveAtSwap(HoldIdx);
		}
	}

	if (PendingStrikeReturn.IsSet())
	{
		PendingStrikeReturn->DelayRemaining -= DeltaSeconds;
		if (PendingStrikeReturn->DelayRemaining <= 0.0f)
		{
			const EBattleFlowState CurrentState = Flow.GetState();
			const FBattleSimulation& Sim = GetSimulation();
			const int32 ReturnIndex = PendingStrikeReturn->CombatantIndex;
			const bool bCanPresentReturn = (CurrentState == EBattleFlowState::Presenting || CurrentState == EBattleFlowState::AwaitingCommand);
			const bool bLivingCombatant = (ReturnIndex >= 0 && ReturnIndex < Sim.NumCombatants() && Sim.GetCombatant(ReturnIndex).IsAlive());
			if (bCanPresentReturn && bLivingCombatant)
			{
				if (ABattleCombatantActor* ReturnActor = GetCombatantActor(ReturnIndex))
				{
					ReturnActor->ReturnHome(PendingStrikeReturn->ReturnDuration);
				}
				if (PendingStrikeReturn->bResetCameraToOverview && CameraRig)
				{
					const FVector ArenaCenter = GetArenaCenterLocation();
					CameraRig->SetShot(EBattleShot::Overview, ArenaCenter, ArenaCenter);
				}
			}
			PendingStrikeReturn.Reset();
		}
	}

	const double NowSeconds = GetNow();
	Flow.Tick(static_cast<double>(DeltaSeconds), NowSeconds);

	if (Flow.GetState() == EBattleFlowState::Striking)
	{
		if (ABattleCombatantActor* StrikerActor = GetCombatantActor(Flow.GetSimulation().GetActiveCombatant()))
		{
			StrikerActor->SyncStrikeAnimation(Flow, NowSeconds);
		}
	}

	if (AudioPlayer)
	{
		AudioPlayer->TickStrikeAudio(Flow, NowSeconds);
		AudioPlayer->TickMusic(DeltaSeconds, Flow.GetState(), Flow.GetSimulation());
	}

	if (bAutoPlay && Flow.GetState() == EBattleFlowState::AwaitingCommand)
	{
		RunAutoPlayStep();
	}
}

void ABattleDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (CinematicPlayer)
	{
		CinematicPlayer->Shutdown();
	}
	if (AudioPlayer)
	{
		AudioPlayer->Shutdown();
	}
	if (VfxPlayer)
	{
		VfxPlayer->Shutdown(CombatantActors);
	}
	Flow.OnEvent.RemoveAll(this);
	Flow.OnStateChanged.RemoveAll(this);
	bFlowBound = false;
	PendingHolds.Reset();
	PendingStrikeReturn.Reset();
	Super::EndPlay(EndPlayReason);
}

void ABattleDirector::HandleFlowEvent(const FBattleEvent& Event, bool bLive)
{
	ABattleCombatantActor* SourceActor = GetCombatantActor(Event.Source);
	ABattleCombatantActor* TargetActor = GetCombatantActor(Event.Target);
	const FVector ArenaCenter = GetArenaCenterLocation();

	switch (Event.Type)
	{
	case EBattleEventType::BattleStarted:
		if (CameraRig)
		{
			CameraRig->SetShot(EBattleShot::Overview, ArenaCenter, ArenaCenter);
			CameraRig->SnapToShot();
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::TurnStarted:
		if (PendingStrikeReturn.IsSet())
		{
			PendingStrikeReturn->bResetCameraToOverview = false;
		}
		if (SourceActor)
		{
			if (SourceActor->GetSide() == EBattleSide::Party)
			{
				SourceActor->SetDefending(false);
			}
			if (CameraRig)
			{
				CameraRig->SetShot(
					EBattleShot::ActorFocus,
					SourceActor->GetFocusLocation(),
					GetOpposingSideCenterLocation(SourceActor->GetSide()));
			}
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::EnemyActionChosen:
		if (PendingStrikeReturn.IsSet())
		{
			PendingStrikeReturn->bResetCameraToOverview = false;
		}
		if (SourceActor && TargetActor)
		{
			const EEnemyAction EnemyAction = static_cast<EEnemyAction>(Event.Index);
			SourceActor->NotifyEnemyAttack(EnemyAction == EEnemyAction::StrongAttack, TargetActor->GetActorLocation());
			if (CameraRig)
			{
				CameraRig->SetShot(EBattleShot::TargetFocus, TargetActor->GetFocusLocation(), SourceActor->GetFocusLocation());
			}
		}
		break;

	case EBattleEventType::EnemyBuffed:
		if (SourceActor)
		{
			SourceActor->NotifyEnemyBuff();
			if (GetWorld() && GetWorld()->HasBegunPlay())
			{
				SourceActor->BP_OnVisualCue(EBattleVisualCue::Ascend);
			}
			if (CameraRig)
			{
				CameraRig->SetShot(
					EBattleShot::ActorFocus,
					SourceActor->GetFocusLocation(),
					GetOpposingSideCenterLocation(EBattleSide::Enemy));
			}
		}
		break;

	case EBattleEventType::BossPhaseShifted:
		if (PendingStrikeReturn.IsSet())
		{
			PendingStrikeReturn->bResetCameraToOverview = false;
		}
		if (SourceActor)
		{
			FLinearColor BodyTint(0.92f, 0.78f, 0.34f, 1.0f);
			FLinearColor WepTint(0.98f, 0.82f, 0.34f, 1.0f);
			if (Event.Element == EBattleElement::Ember)
			{
				BodyTint = FLinearColor(0.96f, 0.36f, 0.14f, 1.0f);
				WepTint = FLinearColor(1.00f, 0.68f, 0.18f, 1.0f);
			}
			else if (Event.Element == EBattleElement::Eclipse)
			{
				BodyTint = FLinearColor(0.48f, 0.20f, 0.78f, 1.0f);
				WepTint = FLinearColor(0.76f, 0.42f, 0.98f, 1.0f);
			}
			SourceActor->SetPhaseTintOverride(BodyTint, WepTint);
			SourceActor->NotifyEnemyBuff();
		}
		if (CameraRig)
		{
			CameraRig->AddShake(ShakeHeavy, 0.32f);
		}
		break;

	case EBattleEventType::BossJudgmentWindup:
		if (PendingStrikeReturn.IsSet())
		{
			PendingStrikeReturn->bResetCameraToOverview = false;
		}
		if (SourceActor)
		{
			SourceActor->NotifyEnemyBuff();
			if (CameraRig)
			{
				CameraRig->SetShot(
					EBattleShot::ActorFocus,
					SourceActor->GetFocusLocation(),
					GetOpposingSideCenterLocation(EBattleSide::Enemy));
			}
		}
		break;

	case EBattleEventType::BossJudgmentUnleashed:
		if (PendingStrikeReturn.IsSet())
		{
			PendingStrikeReturn->bResetCameraToOverview = false;
		}
		if (SourceActor)
		{
			SourceActor->NotifyEnemyAttack(true, GetOpposingSideCenterLocation(EBattleSide::Enemy));
		}
		if (CameraRig)
		{
			CameraRig->AddShake(ShakeHeavy, 0.35f);
		}
		break;

	case EBattleEventType::ChainStrikeBegan:
		bPendingCounterAnimRetaliation = false;
		PendingStrikeReturn.Reset();
		if (SourceActor && TargetActor)
		{
			const FVector StrikePos = FBattleFormation::StrikePosition(SourceActor->GetHomeLocation(), TargetActor->GetHomeLocation());
			const FVector FocusOffset = SourceActor->GetFocusLocation() - SourceActor->GetActorLocation();
			SourceActor->MoveTo(StrikePos, 0.25f);
			if (const FChainStrikeRun* ActiveChain = GetSimulation().GetActiveChainRun())
			{
				SourceActor->NotifyChainStrikeBegan(ActiveChain->GetDefinition());
			}
			if (CameraRig)
			{
				CameraRig->SetShot(EBattleShot::StrikeCloseUp, StrikePos + FocusOffset, TargetActor->GetFocusLocation(), 0.14f);
			}
		}
		break;

	case EBattleEventType::AscendedStrikeBegan:
		bPendingCounterAnimRetaliation = false;
		PendingStrikeReturn.Reset();
		if (SourceActor && TargetActor)
		{
			const FVector StrikePos = FBattleFormation::StrikePosition(SourceActor->GetHomeLocation(), TargetActor->GetHomeLocation());
			const FVector FocusOffset = SourceActor->GetFocusLocation() - SourceActor->GetActorLocation();
			SourceActor->MoveTo(StrikePos, 0.25f);
			SourceActor->NotifyAscendedStrikeBegan(Event.Amount);
			if (CameraRig)
			{
				CameraRig->SetShot(EBattleShot::StrikeCloseUp, StrikePos + FocusOffset, TargetActor->GetFocusLocation(), 0.14f);
			}
		}
		break;

	case EBattleEventType::BeatJudged:
	{
		const double DisplayTime = (Flow.GetState() == EBattleFlowState::Striking)
			? Flow.GetStrikeElapsed(GetNow())
			: -1.0;
		if (Event.BeatResult == EBeatResult::Perfect || Event.BeatResult == EBeatResult::Good)
		{
			const float HitStop = (Event.BeatResult == EBeatResult::Perfect) ? HitStopPerfect : HitStopGood;
			if (SourceActor)
			{
				SourceActor->PlayStrikeJab();
				SourceActor->ApplyHitStop(HitStop);
				SourceActor->NotifyBeatJudged(Event.Index, Event.BeatResult, DisplayTime);
			}
			if (TargetActor)
			{
				TargetActor->ApplyHitStop(HitStop);
			}
			if (CameraRig)
			{
				CameraRig->AddShake(ShakeLight, 0.16f);
			}
		}
		else
		{
			bPendingCounterAnimRetaliation = Event.bFlag;
			if (SourceActor)
			{
				SourceActor->NotifyBeatJudged(Event.Index, Event.BeatResult, DisplayTime);
			}
		}
		break;
	}

	case EBattleEventType::DialJudged:
		if (Event.bFlag)
		{
			if (SourceActor)
			{
				SourceActor->PlayStrikeJab();
				SourceActor->ApplyHitStop(HitStopGood);
				SourceActor->NotifyDialJudged(Event.Index, true);
			}
			if (TargetActor)
			{
				TargetActor->ApplyHitStop(HitStopGood);
			}
			if (CameraRig)
			{
				CameraRig->AddShake(ShakeLight, 0.16f);
			}
		}
		else if (SourceActor)
		{
			SourceActor->NotifyDialJudged(Event.Index, false);
		}
		break;

	case EBattleEventType::DamageDealt:
		if (TargetActor && Event.Source != Event.Target)
		{
			const FBattleSimulation& Sim = GetSimulation();
			bool bHeavy = false;
			if (Event.Target >= 0 && Event.Target < Sim.NumCombatants())
			{
				const int32 VictimMaxHP = Sim.GetCombatant(Event.Target).Setup.Stats.MaxHP;
				bHeavy = (VictimMaxHP > 0) && (Event.Amount * 5 >= VictimMaxHP);
			}
			if (bPendingCounterAnimRetaliation
				&& SourceActor
				&& SourceActor->GetSide() == EBattleSide::Enemy)
			{
				bPendingCounterAnimRetaliation = false;
				SourceActor->NotifyCounterRetaliation(TargetActor->GetActorLocation());
			}
			TargetActor->PlayHitReaction(bHeavy);
			if (CameraRig)
			{
				CameraRig->AddShake(bHeavy ? ShakeHeavy : ShakeLight, bHeavy ? 0.28f : 0.16f);
			}
		}
		break;

	case EBattleEventType::Defended:
		if (SourceActor)
		{
			SourceActor->SetDefending(true);
		}
		break;

	case EBattleEventType::SpellCast:
		if (SourceActor)
		{
			SourceActor->PlayStrikeJab();
		}
		if (CameraRig)
		{
			if (TargetActor != nullptr)
			{
				const FVector OtherLocation = SourceActor ? SourceActor->GetFocusLocation() : ArenaCenter;
				CameraRig->SetShot(EBattleShot::TargetFocus, TargetActor->GetFocusLocation(), OtherLocation);
			}
			else
			{
				CameraRig->SetShot(EBattleShot::Overview, ArenaCenter, ArenaCenter);
			}
			CameraRig->AddShake(ShakeLight, 0.2f);
		}
		break;

	case EBattleEventType::StatusTicked:
		if (TargetActor)
		{
			TargetActor->PlayHitReaction(false);
		}
		if (CameraRig)
		{
			CameraRig->AddShake(ShakeLight, 0.14f);
		}
		break;

	case EBattleEventType::Ascended:
		LastAscendedCombatantIndex = Event.Source;
		if (SourceActor)
		{
			SourceActor->SetAscended(true);
			if (CameraRig)
			{
				CameraRig->SetShot(
					EBattleShot::ActorFocus,
					SourceActor->GetFocusLocation(),
					GetOpposingSideCenterLocation(SourceActor->GetSide()));
			}
		}
		if (CinematicPlayer)
		{
			CinematicPlayer->StartAscendCinematic(
				*this,
				Event.Source,
				FTransform(SourceActor ? SourceActor->GetHomeLocation() : FVector::ZeroVector),
				SourceActor ? SourceActor->GetBaseTint() : FLinearColor::White);
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::AscensionEnded:
		if (SourceActor)
		{
			SourceActor->SetAscended(false);
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::CombatantDefeated:
		if (TargetActor)
		{
			TargetActor->PlayDefeat();
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::Revived:
		if (TargetActor)
		{
			TargetActor->PlayRevive();
		}
		RefreshArenaAscensionMood();
		break;

	case EBattleEventType::ChainStrikeEnded:
	case EBattleEventType::AscendedStrikeEnded:
		bPendingCounterAnimRetaliation = false;
		if (Pacing.StrikeEnded > 0.0f)
		{
			FPendingStrikeReturn Pending;
			Pending.CombatantIndex = Event.Source;
			Pending.DelayRemaining = FMath::Clamp(Pacing.StrikeEnded * 0.52f, 0.25f, 0.38f);
			Pending.ReturnDuration = 0.3f;
			Pending.bResetCameraToOverview = true;
			PendingStrikeReturn = Pending;
		}
		else
		{
			PendingStrikeReturn.Reset();
			if (SourceActor)
			{
				SourceActor->ReturnHome(0.3f);
			}
			if (CameraRig)
			{
				CameraRig->SetShot(EBattleShot::Overview, ArenaCenter, ArenaCenter);
			}
		}
		break;

	case EBattleEventType::Victory:
	{
		PendingStrikeReturn.Reset();
		const FBattleSimulation& Sim = GetSimulation();
		FVector VictorySubject = GetSideCenterLocation(EBattleSide::Party);
		bool bFoundLead = false;
		for (int32 Idx = 0; Idx < Sim.NumCombatants(); ++Idx)
		{
			const FCombatantState& Combatant = Sim.GetCombatant(Idx);
			if (Combatant.Setup.Side == EBattleSide::Party && Combatant.IsAlive())
			{
				if (ABattleCombatantActor* HeroActor = GetCombatantActor(Idx))
				{
					HeroActor->PlayVictory();
					if (!bFoundLead)
					{
						VictorySubject = HeroActor->GetFocusLocation();
						bFoundLead = true;
					}
				}
			}
		}
		if (CameraRig)
		{
			CameraRig->SetShot(EBattleShot::Victory, VictorySubject, ArenaCenter);
		}
		RefreshArenaAscensionMood();
		if (bUseCampaignState && !bHasCampaignVictorySummary)
		{
			if (UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
			{
				if (CampaignSub->GetCampaignDefinition())
				{
					CampaignSub->RecordBattleVictory(GetSimulation(), Event.Amount, LastVictorySummary);
					bHasCampaignVictorySummary = true;
					if (CampaignSub->HasActiveFieldEncounter())
					{
						CampaignSub->CompleteFieldBattleVictory();
					}
				}
			}
		}
		break;
	}

	case EBattleEventType::Defeat:
	{
		PendingStrikeReturn.Reset();
		if (CameraRig)
		{
			CameraRig->SetShot(EBattleShot::Overview, ArenaCenter, ArenaCenter);
		}
		RefreshArenaAscensionMood();
		if (bUseCampaignState)
		{
			if (UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
			{
				if (CampaignSub->GetCampaignDefinition() && CampaignSub->HasActiveFieldEncounter())
				{
					CampaignSub->CompleteFieldBattleDefeatOrRetreat(true);
				}
			}
		}
		break;
	}

	default:
		break;
	}

	if (AudioPlayer)
	{
		AudioPlayer->HandleBattleEvent(Event, GetSimulation());
	}
	if (VfxPlayer)
	{
		VfxPlayer->HandleBattleEvent(Event, GetSimulation(), CombatantActors);
	}

	OnPresentEvent.Broadcast(Event, bLive);
}

void ABattleDirector::HandleFlowStateChanged(EBattleFlowState NewState)
{
	OnFlowStateChanged.Broadcast(NewState);
}

void ABattleDirector::HandleCinematicStateChanged(bool bInActive)
{
	if (!bInActive)
	{
		Flow.SkipCurrentEventDuration(EBattleEventType::Ascended);
	}
	RefreshArenaAscensionMood();
	OnCinematicStateChanged.Broadcast(bInActive);
}

void ABattleDirector::RefreshArenaAscensionMood()
{
	if (!Arena)
	{
		return;
	}

	const FBattleSimulation& Sim = GetSimulation();
	const bool bAscendPresentationActive = IsCinematicActive() || (CinematicPlayer != nullptr && CinematicPlayer->IsHoldingPresentation());
	if (bAscendPresentationActive && CombatantActors.IsValidIndex(LastAscendedCombatantIndex) && CombatantActors[LastAscendedCombatantIndex])
	{
		Arena->SetAscensionMood(true, CombatantActors[LastAscendedCombatantIndex]->GetBaseTint());
		return;
	}

	auto IsLivingAscendedPartyIndex = [&Sim](int32 Index) -> bool
	{
		if (Index < 0 || Index >= Sim.NumCombatants())
		{
			return false;
		}
		const FCombatantState& State = Sim.GetCombatant(Index);
		return State.Setup.Side == EBattleSide::Party && State.IsAlive() && State.IsAscended();
	};

	if (Sim.GetPhase() != EBattlePhase::NotStarted)
	{
		const int32 ActiveIdx = Sim.GetActiveCombatant();
		if (IsLivingAscendedPartyIndex(ActiveIdx))
		{
			const ABattleCombatantActor* ActiveActor = GetCombatantActor(ActiveIdx);
			Arena->SetAscensionMood(true, ActiveActor ? ActiveActor->GetBaseTint() : FLinearColor::White);
			return;
		}

		if (IsLivingAscendedPartyIndex(LastAscendedCombatantIndex))
		{
			const ABattleCombatantActor* LastActor = GetCombatantActor(LastAscendedCombatantIndex);
			Arena->SetAscensionMood(true, LastActor ? LastActor->GetBaseTint() : FLinearColor::White);
			return;
		}

		for (int32 Idx = 0; Idx < Sim.NumCombatants(); ++Idx)
		{
			if (IsLivingAscendedPartyIndex(Idx))
			{
				const ABattleCombatantActor* Actor = GetCombatantActor(Idx);
				Arena->SetAscensionMood(true, Actor ? Actor->GetBaseTint() : FLinearColor::White);
				return;
			}
		}
	}

	if (IsCinematicActive())
	{
		const int32 ActiveIdx = Sim.GetActiveCombatant();
		const ABattleCombatantActor* ActiveActor = GetCombatantActor(ActiveIdx);
		Arena->SetAscensionMood(true, ActiveActor ? ActiveActor->GetBaseTint() : FLinearColor::White);
		return;
	}

	Arena->SetAscensionMood(false, FLinearColor::White);
}

void ABattleDirector::RunAutoPlayStep()
{
	const FBattleSimulation& Sim = Flow.GetSimulation();
	const int32 ActiveIdx = Sim.GetActiveCombatant();
	if (ActiveIdx < 0 || ActiveIdx >= Sim.NumCombatants())
	{
		return;
	}

	const FCombatantState& ActiveHero = Sim.GetCombatant(ActiveIdx);
	if (!ActiveHero.IsAscended() && ActiveHero.Spirit >= BattleRules::MaxSpirit)
	{
		Flow.SubmitCommand(EBattleCommand::Ascend);
		return;
	}

	for (int32 Idx = 0; Idx < Sim.NumCombatants(); ++Idx)
	{
		const FCombatantState& Candidate = Sim.GetCombatant(Idx);
		if (Candidate.Setup.Side == EBattleSide::Enemy && Candidate.IsAlive())
		{
			Flow.SubmitCommand(EBattleCommand::Attack, Idx);
			return;
		}
	}
}

FVector ABattleDirector::GetArenaCenterLocation() const
{
	return Arena ? Arena->GetCenter() : FVector::ZeroVector;
}

FVector ABattleDirector::GetSideCenterLocation(EBattleSide Side) const
{
	const FBattleSimulation& Sim = Flow.GetSimulation();
	FVector Accumulator = FVector::ZeroVector;
	int32 Count = 0;

	for (int32 Idx = 0; Idx < CombatantActors.Num(); ++Idx)
	{
		const ABattleCombatantActor* Actor = CombatantActors[Idx];
		if (!Actor || Actor->GetSide() != Side)
		{
			continue;
		}
		if (Idx < Sim.NumCombatants() && !Sim.GetCombatant(Idx).IsAlive())
		{
			continue;
		}
		Accumulator += Actor->GetFocusLocation();
		++Count;
	}

	if (Count > 0)
	{
		return Accumulator / static_cast<double>(Count);
	}

	const double FallbackX = (Side == EBattleSide::Party) ? -FBattleFormation::SideOffset : FBattleFormation::SideOffset;
	return GetArenaCenterLocation() + FVector(FallbackX, 0.0, 130.0);
}

FVector ABattleDirector::GetOpposingSideCenterLocation(EBattleSide Side) const
{
	return GetSideCenterLocation(Side == EBattleSide::Party ? EBattleSide::Enemy : EBattleSide::Party);
}
