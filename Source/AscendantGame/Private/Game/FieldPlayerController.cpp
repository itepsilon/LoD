#include "Game/FieldPlayerController.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldInteractable.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldShrineActor.h"
#include "Field/SelesVillageLayout.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/SelesFieldGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
#include "Input/AscendantInputSettings.h"
#include "Input/FieldInputConfig.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleText.h"
#include "UI/FieldHUDWidget.h"

namespace
{
	bool IsSelesFieldWorld(const UWorld* InWorld)
	{
		return InWorld && InWorld->GetAuthGameMode<ASelesFieldGameMode>() != nullptr;
	}

	void ExtractFieldCampaignCoreSpecs(
		const UAscendantCampaignSubsystem* InSub,
		TArray<FHeroCampaignSpec>& OutHeroes,
		TArray<FBattleItemSpec>& OutCatalog,
		TArray<FEncounterCampaignSpec>& OutEncounters,
		TArray<FBattleGearSpec>& OutGearCatalog)
	{
		OutHeroes.Reset();
		OutCatalog.Reset();
		OutEncounters.Reset();
		OutGearCatalog.Reset();
		if (!InSub)
		{
			return;
		}
		if (const UCampaignDefinition* Def = InSub->GetCampaignDefinition())
		{
			TArray<FBattleInventorySlot> UnusedStartingInv;
			TArray<FBattleArmorySlot> UnusedStartingArmory;
			Def->BuildCoreSpecs(OutHeroes, OutCatalog, UnusedStartingInv, OutEncounters, OutGearCatalog, UnusedStartingArmory);
		}
	}

	FString FormatLootSummaryText(
		const UCampaignDefinition* InCampaignDef,
		const TArray<FBattleInventorySlot>& InItems,
		const TArray<FName>& InGearIds = {})
	{
		TArray<FString> Parts;
		for (const FBattleInventorySlot& Slot : InItems)
		{
			if (Slot.ItemId.IsNone() || Slot.Quantity <= 0)
			{
				continue;
			}
			FText ItemName = FText::FromName(Slot.ItemId);
			if (InCampaignDef)
			{
				if (const UBattleItemDefinition* ItemDef = InCampaignDef->FindItemDefinition(Slot.ItemId))
				{
					if (!ItemDef->DisplayName.IsEmpty())
					{
						ItemName = ItemDef->DisplayName;
					}
				}
			}
			Parts.Add(BattleText::Format(TEXT("Camp_ItemRow"), { ItemName, FText::AsNumber(Slot.Quantity) }).ToString());
		}
		for (const FName GearId : InGearIds)
		{
			if (GearId.IsNone())
			{
				continue;
			}
			FText GearName = FText::FromName(GearId);
			if (InCampaignDef)
			{
				if (const UBattleGearDefinition* GearDef = InCampaignDef->FindGearDefinition(GearId))
				{
					if (!GearDef->DisplayName.IsEmpty())
					{
						GearName = GearDef->DisplayName;
					}
				}
			}
			Parts.Add(GearName.ToString());
		}
		return FString::Join(Parts, TEXT(", "));
	}
}

AFieldPlayerController::AFieldPlayerController()
{
	bShowMouseCursor = false;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AFieldPlayerController::EnsureInputConfig()
{
	if (!InputConfig)
	{
		const UAscendantInputSettings* Settings = GetDefault<UAscendantInputSettings>();
		InputConfig = UFieldInputConfig::Create(this, *Settings);
	}
}

void AFieldPlayerController::EnsureHUD()
{
	if (HUDWidget)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const bool bCanCreateHUD = (LocalPlayer != nullptr) || (Player == nullptr && World->GetNetMode() == NM_Standalone);
	if (!bCanCreateHUD)
	{
		return;
	}

	HUDWidget = LocalPlayer
		? CreateWidget<UFieldHUDWidget>(this, UFieldHUDWidget::StaticClass())
		: CreateWidget<UFieldHUDWidget>(World, UFieldHUDWidget::StaticClass());
	if (!HUDWidget)
	{
		return;
	}

	if (UBattleOptionsWidget* OptsWidget = HUDWidget->GetOptionsWidget())
	{
		OptsWidget->OnIndexClicked.AddUObject(this, &AFieldPlayerController::HandleOptionsIndexClicked);
	}
	if (UBattleCalibrationWidget* CalibWidget = HUDWidget->GetCalibrationWidget())
	{
		CalibWidget->OnPulseCrossed.AddUObject(this, &AFieldPlayerController::HandleCalibrationPulseCrossed);
		CalibWidget->OnApplyClicked.BindUObject(this, &AFieldPlayerController::HandleCalibrationApplyClicked);
	}
	if (UBattleCampWidget* CampWdg = HUDWidget->GetCampWidget())
	{
		CampWdg->OnTabClicked.AddUObject(this, &AFieldPlayerController::HandleCampTabClicked);
		CampWdg->OnRowClicked.AddUObject(this, &AFieldPlayerController::HandleCampRowClicked);
		CampWdg->OnSubActionClicked.AddUObject(this, &AFieldPlayerController::HandleCampSubActionClicked);
		CampWdg->OnCloseClicked.AddUObject(this, &AFieldPlayerController::HandleCampCloseClicked);
	}

	if (LocalPlayer && World->GetGameViewport())
	{
		HUDWidget->AddToViewport(0);
	}

	SyncFieldHudAndHeroState();
}

void AFieldPlayerController::UpdateMouseCursorForModalState()
{
	const bool bModalOpen = (ActiveModal != EActiveModal::None);
	bShowMouseCursor = bModalOpen;

	if (GetLocalPlayer())
	{
		if (bModalOpen)
		{
			FInputModeGameAndUI InputMode;
			InputMode.SetHideCursorDuringCapture(false);
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(InputMode);
		}
		else
		{
			SetInputMode(FInputModeGameOnly());
		}
	}
}

UAscendantCampaignSubsystem* AFieldPlayerController::GetCampaignSubsystem() const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr;
}

AFieldHeroCharacter* AFieldPlayerController::GetFieldHero() const
{
	return Cast<AFieldHeroCharacter>(GetPawn());
}

const FFieldSanctumPlacement& AFieldPlayerController::ResolveLayout()
{
	if (const UWorld* World = GetWorld())
	{
		if (const AAscendantFieldGameMode* FieldGM = World->GetAuthGameMode<AAscendantFieldGameMode>())
		{
			if (!FieldGM->GetLayout().Zones.IsEmpty())
			{
				return FieldGM->GetLayout();
			}
		}
	}
	if (!bFallbackLayoutBuilt)
	{
		FallbackLayout = FFieldSanctumLayout::BuildSanctumApproach();
		bFallbackLayoutBuilt = true;
	}
	return FallbackLayout;
}

void AFieldPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	EnsureInputConfig();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !InputConfig)
	{
		return;
	}

	EnhancedInput->BindAction(InputConfig->Move, ETriggerEvent::Triggered, this, &AFieldPlayerController::OnMove);
	EnhancedInput->BindAction(InputConfig->Look, ETriggerEvent::Triggered, this, &AFieldPlayerController::OnLook);
	EnhancedInput->BindAction(InputConfig->LookStick, ETriggerEvent::Triggered, this, &AFieldPlayerController::OnLookStick);
	EnhancedInput->BindAction(InputConfig->Sprint, ETriggerEvent::Started, this, &AFieldPlayerController::OnSprintStarted);
	EnhancedInput->BindAction(InputConfig->Sprint, ETriggerEvent::Completed, this, &AFieldPlayerController::OnSprintEnded);
	EnhancedInput->BindAction(InputConfig->Sprint, ETriggerEvent::Canceled, this, &AFieldPlayerController::OnSprintEnded);

	EnhancedInput->BindAction(InputConfig->Interact, ETriggerEvent::Started, this, &AFieldPlayerController::OnInteractInput);
	EnhancedInput->BindAction(InputConfig->OpenCamp, ETriggerEvent::Started, this, &AFieldPlayerController::OnOpenCampInput);
	EnhancedInput->BindAction(InputConfig->OpenOptions, ETriggerEvent::Started, this, &AFieldPlayerController::OnOptionsInput);

	EnhancedInput->BindAction(InputConfig->Confirm, ETriggerEvent::Started, this, &AFieldPlayerController::OnConfirmInput);
	EnhancedInput->BindAction(InputConfig->Cancel, ETriggerEvent::Started, this, &AFieldPlayerController::OnCancelInput);
	EnhancedInput->BindAction(InputConfig->NavigateUp, ETriggerEvent::Started, this, &AFieldPlayerController::OnNavigateUp);
	EnhancedInput->BindAction(InputConfig->NavigateDown, ETriggerEvent::Started, this, &AFieldPlayerController::OnNavigateDown);
	EnhancedInput->BindAction(InputConfig->NavigateLeft, ETriggerEvent::Started, this, &AFieldPlayerController::OnNavigateLeft);
	EnhancedInput->BindAction(InputConfig->NavigateRight, ETriggerEvent::Started, this, &AFieldPlayerController::OnNavigateRight);

	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AFieldPlayerController::OnCampPrevTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AFieldPlayerController::OnCampNextTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AFieldPlayerController::OnCampPrevTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AFieldPlayerController::OnCampNextTab).bConsumeInput = false;
}

void AFieldPlayerController::BeginPlay()
{
	Super::BeginPlay();
	EnsureInputConfig();

	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -55.0f;
		PlayerCameraManager->ViewPitchMax = 20.0f;
	}

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
		{
			if (InputConfig && InputConfig->Context)
			{
				Subsystem->AddMappingContext(InputConfig->Context, 0);
			}
		}
	}

	UpdateMouseCursorForModalState();
	EnsureHUD();
	SyncArrivalFromGameMode();
}

void AFieldPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	bHasPrevHeroLocation = false;
	if (InPawn)
	{
		PrevHeroLocation = InPawn->GetActorLocation();
		bHasPrevHeroLocation = true;
	}
	SyncArrivalFromGameMode();
}

void AFieldPlayerController::SyncArrivalFromGameMode()
{
	if (const UWorld* World = GetWorld())
	{
		if (AAscendantFieldGameMode* FieldGM = World->GetAuthGameMode<AAscendantFieldGameMode>())
		{
			float InitialThreat = 0.0f;
			float InitialGrace = 0.0f;
			bool bArrivalFadeIn = false;
			if (FieldGM->ConsumeInitialArrivalState(InitialThreat, InitialGrace, bArrivalFadeIn))
			{
				const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
				const bool bPacified = (Sub != nullptr && Sub->IsCampaignCleared());
				const FFieldSanctumPlacement& Layout = ResolveLayout();
				const FVector RefLoc = GetPawn()
					? GetPawn()->GetActorLocation()
					: (FieldGM->GetStage() ? FieldGM->GetInitialSpawnLocation() : FFieldSanctumLayout::GetShrineSpawnLocation());
				const int32 ZoneIdx = FFieldSanctumLayout::FindZoneAtLocation(Layout, RefLoc);
				if (Layout.Zones.IsValidIndex(ZoneIdx))
				{
					const FFieldZoneSpec& Zone = Layout.Zones[ZoneIdx];
					ThreatModel.SetZone(
						ZoneIdx,
						bPacified ? false : Zone.bHostile,
						bPacified ? 0.0f : Zone.ThreatTriggerDistanceCm);
				}
				ThreatModel.Reset(bPacified ? 0.0f : InitialThreat, bPacified ? 0.0f : InitialGrace);

				if (bArrivalFadeIn)
				{
					ArrivalFadeRemainingSeconds = ArrivalFadeDurationSeconds;
					if (HUDWidget)
					{
						HUDWidget->SetTransitionOverlay(FLinearColor(0.03f, 0.04f, 0.08f, 1.0f), 1.0f);
					}
				}
			}
		}
	}

	if (const APawn* ControlledPawn = GetPawn())
	{
		PrevHeroLocation = ControlledPawn->GetActorLocation();
		bHasPrevHeroLocation = true;
	}

	SyncFieldHudAndHeroState();
}

void AFieldPlayerController::SyncFieldHudAndHeroState()
{
	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	const bool bIsSeles = IsSelesFieldWorld(GetWorld());
	const bool bPacified = !bIsSeles && (Sub != nullptr && Sub->IsCampaignCleared());
	if (bIsSeles)
	{
		ThreatModel.SetZone(0, false, 0.0f);
		ThreatModel.Reset(0.0f, 0.0f);
		if (HUDWidget)
		{
			HUDWidget->RefreshZone(FText::FromString(TEXT("Seles Village")));
		}
	}
	else
	{
		const FFieldSanctumPlacement& Layout = ResolveLayout();
		const FVector RefLoc = GetPawn() ? GetPawn()->GetActorLocation() : FFieldSanctumLayout::GetShrineSpawnLocation();
		const int32 ZoneIdx = FFieldSanctumLayout::FindZoneAtLocation(Layout, RefLoc);
		if (Layout.Zones.IsValidIndex(ZoneIdx))
		{
			const FFieldZoneSpec& Zone = Layout.Zones[ZoneIdx];
			ThreatModel.SetZone(
				ZoneIdx,
				bPacified ? false : Zone.bHostile,
				bPacified ? 0.0f : Zone.ThreatTriggerDistanceCm);
			if (HUDWidget)
			{
				HUDWidget->RefreshZone(BattleText::Get(*Zone.LocalizationKey.ToString()));
			}
		}
		if (bPacified)
		{
			ThreatModel.Reset(0.0f, 0.0f);
		}
	}

	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetThreatVisual(
			bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
			bPacified ? 0.0f : ThreatModel.GetThreatMeter());
		if (Sub)
		{
			if (const UCampaignDefinition* CampaignDef = Sub->GetCampaignDefinition())
			{
				FLinearColor DesiredTint(0.86f, 0.88f, 0.94f, 1.0f);
				FName LeaderHeroId(TEXT("Dart"));
				if (!CampaignDef->Heroes.IsEmpty() && CampaignDef->Heroes[0].Hero)
				{
					DesiredTint = CampaignDef->Heroes[0].Hero->Visual.WeaponTint;
					if (!CampaignDef->Heroes[0].Hero->CombatantId.IsNone())
					{
						LeaderHeroId = CampaignDef->Heroes[0].Hero->CombatantId;
					}
				}
				const TArray<FHeroProgressState>& Party = Sub->GetState().Party;
				const FHeroProgressState* LeaderState = Party.FindByPredicate(
					[LeaderHeroId](const FHeroProgressState& HeroState) { return HeroState.HeroId == LeaderHeroId; });
				if (!LeaderState && !Party.IsEmpty())
				{
					LeaderState = &Party[0];
				}
				if (LeaderState)
				{
					if (const UBattleGearDefinition* WeaponDef = CampaignDef->FindGearDefinition(LeaderState->EquippedGear.WeaponId))
					{
						if (WeaponDef->bOverrideWeaponTint)
						{
							DesiredTint = WeaponDef->WeaponTint;
						}
					}
				}
				Hero->SetWeaponTint(DesiredTint);
			}
		}
	}

	if (HUDWidget)
	{
		HUDWidget->RefreshThreat(
			bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
			bPacified ? 0.0f : ThreatModel.GetThreatMeter(),
			bPacified);
		if (Sub)
		{
			HUDWidget->RefreshPartyStrip(*Sub);
		}
	}
}

void AFieldPlayerController::PlayerTick(float InDeltaTime)
{
	Super::PlayerTick(InDeltaTime);
	StepFieldWorld(InDeltaTime);
}

void AFieldPlayerController::AdvanceFieldSimulationForTesting(float InDeltaSeconds)
{
	StepFieldWorld(InDeltaSeconds);
}

void AFieldPlayerController::EndPlay(const EEndPlayReason::Type InEndPlayReason)
{
	if (HUDWidget)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
		{
			if (InputConfig && InputConfig->Context)
			{
				Subsystem->RemoveMappingContext(InputConfig->Context);
			}
		}
	}

	Super::EndPlay(InEndPlayReason);
}

void AFieldPlayerController::SetWorldPausedForModalOrTransition(bool bInPaused)
{
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		if (bInPaused)
		{
			Hero->SetSprinting(false);
		}
		Hero->SetMovementFrozen(bInPaused);
	}

	if (const UWorld* World = GetWorld())
	{
		if (const AAscendantFieldGameMode* FieldGM = World->GetAuthGameMode<AAscendantFieldGameMode>())
		{
			for (AFieldGuardianActor* Guardian : FieldGM->GetGuardians())
			{
				if (IsValid(Guardian))
				{
					Guardian->SetPatrolPaused(bInPaused);
				}
			}
		}
	}
}

AActor* AFieldPlayerController::FindNearestInteractableActor(const FVector& InHeroLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AActor* BestActor = nullptr;
	double BestDist2D = InteractRangeCm + 1.0;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValid(Candidate))
		{
			continue;
		}
		const IFieldInteractable* Interactable = Cast<IFieldInteractable>(Candidate);
		if (!Interactable || !Interactable->CanInteract())
		{
			continue;
		}
		const FVector TargetLoc = Interactable->GetInteractLocation();
		if (FMath::Abs(InHeroLocation.Z - TargetLoc.Z) > InteractMaxZDeltaCm)
		{
			continue;
		}
		const double Dist2D = FVector::Dist2D(InHeroLocation, TargetLoc);
		if (Dist2D <= InteractRangeCm && Dist2D < BestDist2D)
		{
			BestDist2D = Dist2D;
			BestActor = Candidate;
		}
	}
	return BestActor;
}

void AFieldPlayerController::StepFieldWorld(float InDeltaSeconds)
{
	const float SafeDt = FMath::Max(0.0f, InDeltaSeconds);
	EnsureHUD();

	if (HUDWidget)
	{
		HUDWidget->AdvanceToast(SafeDt);
	}

	if (ArrivalFadeRemainingSeconds > 0.0f && !bBattleTransitionActive)
	{
		ArrivalFadeRemainingSeconds = FMath::Max(0.0f, ArrivalFadeRemainingSeconds - SafeDt);
		const float FadeAlpha = (ArrivalFadeDurationSeconds > 0.0f)
			? (ArrivalFadeRemainingSeconds / ArrivalFadeDurationSeconds)
			: 0.0f;
		if (HUDWidget)
		{
			HUDWidget->SetTransitionOverlay(FLinearColor(0.03f, 0.04f, 0.08f, 1.0f), FadeAlpha);
		}
	}

	if (bBattleTransitionActive)
	{
		SetWorldPausedForModalOrTransition(true);
		TransitionElapsedSeconds += SafeDt;
		const float Alpha = FMath::Clamp(TransitionElapsedSeconds / BattleTransitionDurationSeconds, 0.0f, 1.0f);

		if (AFieldHeroCharacter* Hero = GetFieldHero())
		{
			Hero->SetBattleTransitionAlpha(Alpha);
		}
		if (HUDWidget)
		{
			HUDWidget->SetTransitionOverlay(FLinearColor(1.0f, 0.96f, 0.86f, 1.0f), Alpha);
		}

		if (TransitionElapsedSeconds >= BattleTransitionDurationSeconds && !bTransitionTravelTriggered)
		{
			bTransitionTravelTriggered = true;
			UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
			if (Sub && Sub->BeginFieldEncounter(
				PendingEncounterIndex,
				PendingGuardianId,
				bPendingIsMilestoneGuardian,
				PendingPreBattleLocation,
				PendingPreBattleYaw))
			{
				TravelToBattleLevel();
			}
			else
			{
				bBattleTransitionActive = false;
				bTransitionTravelTriggered = false;
				SetWorldPausedForModalOrTransition(false);
				if (AFieldHeroCharacter* Hero = GetFieldHero())
				{
					Hero->SetBattleTransitionAlpha(0.0f);
				}
				if (HUDWidget)
				{
					HUDWidget->SetTransitionOverlay(FLinearColor(1.0f, 0.96f, 0.86f, 1.0f), 0.0f);
				}
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Calibration && HUDWidget)
	{
		if (UBattleCalibrationWidget* CalibWidget = HUDWidget->GetCalibrationWidget())
		{
			CalibWidget->SetClock(CurrentClockSeconds());
		}
	}

	if (ActiveModal != EActiveModal::None)
	{
		SetWorldPausedForModalOrTransition(true);
		bHasPrevHeroLocation = false;
		if (HUDWidget)
		{
			HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		}
		return;
	}

	SetWorldPausedForModalOrTransition(false);

	AFieldHeroCharacter* Hero = GetFieldHero();
	if (!Hero)
	{
		return;
	}

	if (IsSelesFieldWorld(GetWorld()))
	{
		const FVector HeroLoc = Hero->GetActorLocation();
		if (!FSelesVillageLayout::IsLocationWithinPlayableBounds(HeroLoc))
		{
			TeleportControlledHero(
				FSelesVillageLayout::GetVillageSpawnLocation(),
				FSelesVillageLayout::GetVillageSpawnYaw());
			NearestInteractable = nullptr;
		}
		ThreatModel.SetZone(0, false, 0.0f);
		ThreatModel.Reset(0.0f, 0.0f);
		Hero->SetThreatVisual(EFieldThreatTier::Safe, 0.0f);
		if (HUDWidget)
		{
			HUDWidget->RefreshZone(FText::FromString(TEXT("Seles Village")));
			HUDWidget->RefreshThreat(EFieldThreatTier::Safe, 0.0f, false);
			HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		}
		return;
	}

	const FVector HeroLoc = Hero->GetActorLocation();
	if (HeroLoc.Z < -200.0 || !FFieldSanctumLayout::IsLocationWithinPlayableBounds(HeroLoc))
	{
		const FVector ShrineSpawnLoc = FFieldSanctumLayout::GetShrineSpawnLocation();
		TeleportControlledHero(ShrineSpawnLoc, FFieldSanctumLayout::GetShrineSpawnYaw());
		ApplyZoneAndResetThreat(ShrineSpawnLoc, 0.0f, 1.0f);
		NearestInteractable = nullptr;
		if (HUDWidget)
		{
			HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		}
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	const bool bPacified = (Sub != nullptr && Sub->IsCampaignCleared());

	const FFieldSanctumPlacement& Layout = ResolveLayout();
	const int32 ZoneIdx = FFieldSanctumLayout::FindZoneAtLocation(Layout, HeroLoc);
	if (Layout.Zones.IsValidIndex(ZoneIdx))
	{
		const FFieldZoneSpec& Zone = Layout.Zones[ZoneIdx];
		const bool bZoneChanged = (ZoneIdx != ThreatModel.GetActiveZoneIndex());
		ThreatModel.SetZone(
			ZoneIdx,
			bPacified ? false : Zone.bHostile,
			bPacified ? 0.0f : Zone.ThreatTriggerDistanceCm);
		if (bZoneChanged && HUDWidget)
		{
			HUDWidget->RefreshZone(BattleText::Get(*Zone.LocalizationKey.ToString()));
		}
	}
	if (bPacified)
	{
		ThreatModel.Reset(0.0f, 0.0f);
	}

	float HorizontalDist = 0.0f;
	if (bHasPrevHeroLocation)
	{
		HorizontalDist = static_cast<float>(FVector::Dist2D(PrevHeroLocation, HeroLoc));
		// Ignore large non-locomotion teleport jumps when measuring walking distance.
		if (HorizontalDist > 1500.0f)
		{
			HorizontalDist = 0.0f;
		}
	}
	PrevHeroLocation = HeroLoc;
	bHasPrevHeroLocation = true;

	const bool bThreatTriggered = bPacified ? false : ThreatModel.AdvanceMovement(HorizontalDist, SafeDt);
	Hero->SetThreatVisual(
		bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
		bPacified ? 0.0f : ThreatModel.GetThreatMeter());
	if (HUDWidget)
	{
		HUDWidget->RefreshThreat(
			bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
			bPacified ? 0.0f : ThreatModel.GetThreatMeter(),
			bPacified);
	}

	if (bThreatTriggered)
	{
		int32 DesiredEncounterIndex = 0;
		if (Layout.Zones.IsValidIndex(ZoneIdx) && Layout.Zones[ZoneIdx].EncounterIndex >= 0)
		{
			DesiredEncounterIndex = Layout.Zones[ZoneIdx].EncounterIndex;
		}
		StartBattleEngageTransition(DesiredEncounterIndex, NAME_None, false, HeroLoc, Hero->GetActorRotation().Yaw);
		return;
	}

	const bool bCanAggro = !ThreatModel.IsInGracePeriod();
	if (const UWorld* World = GetWorld())
	{
		if (const AAscendantFieldGameMode* FieldGM = World->GetAuthGameMode<AAscendantFieldGameMode>())
		{
			for (AFieldGuardianActor* Guardian : FieldGM->GetGuardians())
			{
				if (!IsValid(Guardian))
				{
					continue;
				}
				bool bTriggeredEngage = false;
				Guardian->UpdateAlertAndPatrol(SafeDt, HeroLoc, bCanAggro, bTriggeredEngage);
				if (bTriggeredEngage)
				{
					StartBattleEngageTransition(
						Guardian->GetEncounterIndex(),
						Guardian->GetGuardianId(),
						true,
						HeroLoc,
						Hero->GetActorRotation().Yaw);
					return;
				}
			}
		}
	}

	AActor* BestInteractableActor = FindNearestInteractableActor(HeroLoc);
	NearestInteractable = BestInteractableActor;
	if (HUDWidget)
	{
		if (const IFieldInteractable* Interactable = Cast<IFieldInteractable>(BestInteractableActor))
		{
			HUDWidget->SetInteractPrompt(Interactable->GetInteractPrompt(), true);
		}
		else
		{
			HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		}
	}
}

void AFieldPlayerController::StartBattleEngageTransition(
	int32 InEncounterIndex,
	FName InGuardianId,
	bool bInIsMilestoneGuardian,
	const FVector& InPreBattleLocation,
	float InPreBattleYaw)
{
	if (bBattleTransitionActive)
	{
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub || !Sub->GetCampaignDefinition())
	{
		return;
	}

	bBattleTransitionActive = true;
	bTransitionTravelTriggered = false;
	TransitionElapsedSeconds = 0.0f;
	PendingEncounterIndex = InEncounterIndex;
	PendingGuardianId = InGuardianId;
	bPendingIsMilestoneGuardian = bInIsMilestoneGuardian;
	PendingPreBattleLocation = InPreBattleLocation;
	PendingPreBattleYaw = InPreBattleYaw;

	if (ActiveModal != EActiveModal::None)
	{
		ActiveModal = EActiveModal::None;
		UpdateMouseCursorForModalState();
		if (HUDWidget)
		{
			HUDWidget->CloseModal();
		}
	}

	SetWorldPausedForModalOrTransition(true);
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetBattleTransitionAlpha(0.0f);
	}
	if (HUDWidget)
	{
		HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		HUDWidget->ShowToast(BattleText::Get(TEXT("Field_Toast_EncounterEngage")), 1.2f);
		HUDWidget->SetTransitionOverlay(FLinearColor(1.0f, 0.96f, 0.86f, 1.0f), 0.0f);
	}

	PlayUISound(EBattleSoundCue::AscendTransform);
}

void AFieldPlayerController::TravelToBattleLevel()
{
	if (TravelToBattleOverride)
	{
		TravelToBattleOverride();
		return;
	}
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_BattleArena"));
	}
}

void AFieldPlayerController::SetTravelToBattleOverride(TFunction<void()> InOverride)
{
	TravelToBattleOverride = MoveTemp(InOverride);
}

void AFieldPlayerController::HandleInteract()
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}

	AActor* TargetActor = NearestInteractable.Get();
	if (const APawn* ControlledPawn = GetPawn())
	{
		TargetActor = FindNearestInteractableActor(ControlledPawn->GetActorLocation());
	}

	if (IFieldInteractable* Interactable = Cast<IFieldInteractable>(TargetActor))
	{
		if (Interactable->CanInteract())
		{
			Interactable->ExecuteInteract(this);
		}
	}
}

void AFieldPlayerController::HandleShrineInteract(AFieldShrineActor* InShrine)
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}

	UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (Sub)
	{
		Sub->RestAtCamp();
	}
	const bool bPacified = (Sub != nullptr && Sub->IsCampaignCleared());

	ThreatModel.Reset(0.0f, 0.0f);
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetThreatVisual(
			bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
			bPacified ? 0.0f : ThreatModel.GetThreatMeter());
	}
	if (InShrine)
	{
		InShrine->PlayRestShimmer();
	}

	PlayUISound(EBattleSoundCue::Heal);

	if (HUDWidget)
	{
		HUDWidget->RefreshThreat(
			bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
			bPacified ? 0.0f : ThreatModel.GetThreatMeter(),
			bPacified);
		if (Sub)
		{
			HUDWidget->RefreshPartyStrip(*Sub);
		}
		HUDWidget->ShowToast(BattleText::Get(TEXT("Field_Toast_ShrineRested")));
	}
}

void AFieldPlayerController::HandleReliquaryInteract(AFieldReliquaryActor* InReliquary)
{
	if (!InReliquary || ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	if (InReliquary->IsOpened())
	{
		return;
	}

	UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub || !Sub->GetCampaignDefinition())
	{
		return;
	}

	int32 NeededSlots = 0;
	if (Sub->GrantFieldReliquaryLoot(InReliquary->GetReliquaryId(), InReliquary->GetContents(), NeededSlots, InReliquary->GetGearItems()))
	{
		InReliquary->SetOpenedState(true);
		PlayUISound(EBattleSoundCue::MenuConfirm);
		if (HUDWidget)
		{
			const FString SummaryStr = FormatLootSummaryText(
				Sub->GetCampaignDefinition(),
				InReliquary->GetContents(),
				InReliquary->GetGearItems());
			HUDWidget->ShowToast(BattleText::Format(TEXT("Field_Toast_ReliquaryOpened"), { FText::FromString(SummaryStr) }));
		}
	}
	else if (NeededSlots > 0)
	{
		PlayUISound(EBattleSoundCue::MenuBack);
		if (HUDWidget)
		{
			HUDWidget->ShowToast(BattleText::Format(TEXT("Field_Toast_PouchFull"), { FText::AsNumber(NeededSlots) }));
		}
	}
}

void AFieldPlayerController::HandleGuardianInteract(AFieldGuardianActor* InGuardian)
{
	if (!InGuardian || ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	if (InGuardian->IsDefeated())
	{
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	const bool bUnlockedInCampaign = (!Sub || !Sub->GetCampaignDefinition())
		? InGuardian->IsUnlocked()
		: Sub->IsEncounterIndexUnlocked(InGuardian->GetEncounterIndex());

	if (!InGuardian->IsUnlocked() || !bUnlockedInCampaign)
	{
		PlayUISound(EBattleSoundCue::MenuBack);
		if (HUDWidget)
		{
			HUDWidget->ShowToast(BattleText::Get(TEXT("Field_Toast_GuardianLocked")));
		}
		return;
	}

	const APawn* ControlledPawn = GetPawn();
	const FVector PreBattleLoc = ControlledPawn ? ControlledPawn->GetActorLocation() : InGuardian->GetActorLocation();
	const float PreBattleYaw = ControlledPawn ? ControlledPawn->GetActorRotation().Yaw : 0.0f;

	StartBattleEngageTransition(
		InGuardian->GetEncounterIndex(),
		InGuardian->GetGuardianId(),
		true,
		PreBattleLoc,
		PreBattleYaw);
}

void AFieldPlayerController::OpenCampModal()
{
	if (bBattleTransitionActive)
	{
		return;
	}
	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub || !Sub->GetCampaignDefinition())
	{
		return;
	}

	EnsureHUD();
	CampModel.Open();
	ActiveModal = EActiveModal::Camp;
	SetWorldPausedForModalOrTransition(true);
	UpdateMouseCursorForModalState();
	if (HUDWidget)
	{
		HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
	}
	RefreshCampModal();
	PlayUISound(EBattleSoundCue::MenuConfirm);
}

void AFieldPlayerController::CloseCampModal()
{
	ActiveModal = EActiveModal::None;
	if (HUDWidget)
	{
		HUDWidget->CloseModal();
	}
	SetWorldPausedForModalOrTransition(false);
	UpdateMouseCursorForModalState();
	SyncFieldHudAndHeroState();
}

void AFieldPlayerController::RefreshCampModal()
{
	if (!HUDWidget)
	{
		return;
	}
	if (const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem())
	{
		HUDWidget->ShowCamp(CampModel, *Sub);
		HUDWidget->RefreshPartyStrip(*Sub);
	}
}

void AFieldPlayerController::ExecuteCampAction(const FBattleCampAction& InAction)
{
	UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub)
	{
		return;
	}
	const UCampaignDefinition* CampaignDef = Sub->GetCampaignDefinition();
	if (!CampaignDef)
	{
		return;
	}

	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractFieldCampaignCoreSpecs(Sub, Heroes, Catalog, Encounters, GearCatalog);

	switch (InAction.Type)
	{
	case EBattleCampActionType::EquipChain:
		if (Sub->EquipHeroChainStrike(InAction.PrimaryIndex, InAction.TargetId))
		{
			const UChainStrikeDefinition* ChainDef = CampaignDef->FindChainDefinition(InAction.PrimaryIndex, InAction.TargetId);
			const FText ChainName = (ChainDef && !ChainDef->DisplayName.IsEmpty())
				? ChainDef->DisplayName
				: FText::FromName(InAction.TargetId);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_EquippedChain"), { ChainName }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;

	case EBattleCampActionType::EquipGear:
	{
		const EBattleGearSlot TargetSlot = static_cast<EBattleGearSlot>(InAction.SecondaryIndex);
		if (Sub->EquipHeroGear(InAction.PrimaryIndex, TargetSlot, InAction.TargetId))
		{
			SyncFieldHudAndHeroState();
			if (InAction.TargetId.IsNone())
			{
				CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_UnequippedGear")));
			}
			else
			{
				const UBattleGearDefinition* GearDef = CampaignDef->FindGearDefinition(InAction.TargetId);
				const FText GearName = (GearDef && !GearDef->DisplayName.IsEmpty())
					? GearDef->DisplayName
					: FText::FromName(InAction.TargetId);
				CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_EquippedGear"), { GearName }));
			}
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;
	}

	case EBattleCampActionType::UseCampItem:
		if (Sub->UseCampItem(InAction.PrimaryIndex, InAction.SecondaryIndex))
		{
			const UBattleItemDefinition* ItemDef = CampaignDef->FindItemDefinition(InAction.TargetId);
			const FText ItemName = (ItemDef && !ItemDef->DisplayName.IsEmpty())
				? ItemDef->DisplayName
				: FText::FromName(InAction.TargetId);
			CampModel.ClampSelection(Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_UsedItem"), { ItemName }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::Heal);
		}
		break;

	case EBattleCampActionType::RestAtCamp:
	{
		Sub->RestAtCamp();
		const bool bPacified = Sub->IsCampaignCleared();
		ThreatModel.Reset(0.0f, 0.0f);
		if (AFieldHeroCharacter* Hero = GetFieldHero())
		{
			Hero->SetThreatVisual(
				bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
				bPacified ? 0.0f : ThreatModel.GetThreatMeter());
		}
		if (HUDWidget)
		{
			HUDWidget->RefreshThreat(
				bPacified ? EFieldThreatTier::Safe : ThreatModel.GetTier(),
				bPacified ? 0.0f : ThreatModel.GetThreatMeter(),
				bPacified);
		}
		CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_RestDone")));
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::Heal);
		break;
	}

	case EBattleCampActionType::LaunchEncounter:
		if (Sub->IsEncounterIndexUnlocked(InAction.PrimaryIndex))
		{
			const APawn* ControlledPawn = GetPawn();
			const bool bIsSeles = IsSelesFieldWorld(GetWorld());
			const FVector PreBattleLoc = ControlledPawn
				? ControlledPawn->GetActorLocation()
				: (bIsSeles ? FSelesVillageLayout::GetVillageSpawnLocation() : FFieldSanctumLayout::GetShrineSpawnLocation());
			const float PreBattleYaw = ControlledPawn
				? ControlledPawn->GetActorRotation().Yaw
				: (bIsSeles ? FSelesVillageLayout::GetVillageSpawnYaw() : FFieldSanctumLayout::GetShrineSpawnYaw());
			StartBattleEngageTransition(InAction.PrimaryIndex, NAME_None, false, PreBattleLoc, PreBattleYaw);
		}
		else
		{
			PlayUISound(EBattleSoundCue::MenuBack);
		}
		break;

	case EBattleCampActionType::SaveSlot:
		if (const APawn* ControlledPawn = GetPawn())
		{
			Sub->UpdateFieldTransformAndThreat(
				ControlledPawn->GetActorLocation(),
				ControlledPawn->GetActorRotation().Yaw,
				ThreatModel.GetThreatMeter());
		}
		if (Sub->SaveToSlot(InAction.PrimaryIndex))
		{
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_SavedSlot"), { FText::AsNumber(InAction.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;

	case EBattleCampActionType::LoadSlot:
		if (Sub->LoadFromSlot(InAction.PrimaryIndex))
		{
			ApplyLoadedFieldStateAfterCampChange();
			CampModel.ClampSelection(Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_LoadedSlot"), { FText::AsNumber(InAction.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_LoadFailed"), { FText::AsNumber(InAction.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuBack);
		}
		break;

	case EBattleCampActionType::StartNewCampaign:
		Sub->StartNewCampaign();
		ApplyLoadedFieldStateAfterCampChange();
		CampModel.ClampSelection(Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
		CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_NewCampaignDone")));
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuConfirm);
		break;

	case EBattleCampActionType::CloseCamp:
		CloseCampModal();
		PlayUISound(EBattleSoundCue::MenuBack);
		break;

	case EBattleCampActionType::None:
	default:
		break;
	}
}

void AFieldPlayerController::TeleportControlledHero(const FVector& InLocation, float InYaw)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->SetActorLocationAndRotation(
			InLocation,
			FRotator(0.0, InYaw, 0.0),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
		if (ACharacter* Char = Cast<ACharacter>(ControlledPawn))
		{
			if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
			{
				MoveComp->StopMovementImmediately();
			}
		}
		const double ControlPitch = IsSelesFieldWorld(GetWorld()) ? -12.0 : -10.0;
		SetControlRotation(FRotator(ControlPitch, InYaw, 0.0));
		PrevHeroLocation = ControlledPawn->GetActorLocation();
		bHasPrevHeroLocation = true;
	}
	else
	{
		bHasPrevHeroLocation = false;
	}
}

void AFieldPlayerController::ApplyZoneAndResetThreat(const FVector& InLocation, float InThreatMeter, float InGraceSeconds)
{
	if (IsSelesFieldWorld(GetWorld()))
	{
		ThreatModel.SetZone(0, false, 0.0f);
		ThreatModel.Reset(0.0f, 0.0f);
		SyncFieldHudAndHeroState();
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	const bool bPacified = (Sub != nullptr && Sub->IsCampaignCleared());
	const FFieldSanctumPlacement& Layout = ResolveLayout();
	const int32 ZoneIdx = FFieldSanctumLayout::FindZoneAtLocation(Layout, InLocation);
	if (Layout.Zones.IsValidIndex(ZoneIdx))
	{
		const FFieldZoneSpec& Zone = Layout.Zones[ZoneIdx];
		ThreatModel.SetZone(
			ZoneIdx,
			bPacified ? false : Zone.bHostile,
			bPacified ? 0.0f : Zone.ThreatTriggerDistanceCm);
	}
	ThreatModel.Reset(bPacified ? 0.0f : InThreatMeter, bPacified ? 0.0f : InGraceSeconds);

	SyncFieldHudAndHeroState();
}

void AFieldPlayerController::ApplyLoadedFieldStateAfterCampChange()
{
	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	const UWorld* World = GetWorld();
	const bool bIsSeles = IsSelesFieldWorld(World);

	FVector TargetLoc = bIsSeles ? FSelesVillageLayout::GetVillageSpawnLocation() : FFieldSanctumLayout::GetShrineSpawnLocation();
	float TargetYaw = bIsSeles ? FSelesVillageLayout::GetVillageSpawnYaw() : FFieldSanctumLayout::GetShrineSpawnYaw();
	float LoadedThreat = 0.0f;

	if (Sub)
	{
		const FFieldWorldState& FieldState = Sub->GetFieldState();
		const bool bWithinBounds = bIsSeles
			? FSelesVillageLayout::IsLocationWithinPlayableBounds(FieldState.PlayerLocation)
			: FFieldSanctumLayout::IsLocationWithinPlayableBounds(FieldState.PlayerLocation);
		if (FieldState.bHasSavedFieldTransform && bWithinBounds)
		{
			TargetLoc = FieldState.PlayerLocation;
			TargetYaw = FieldState.PlayerYaw;
		}
		LoadedThreat = FieldState.ThreatMeter;
	}

	TeleportControlledHero(TargetLoc, TargetYaw);

	if (World)
	{
		if (AAscendantFieldGameMode* FieldGM = World->GetAuthGameMode<AAscendantFieldGameMode>())
		{
			FieldGM->RefreshWorldActorsFromCampaign();
		}
	}

	ApplyZoneAndResetThreat(TargetLoc, LoadedThreat, 1.0f);
}

void AFieldPlayerController::OpenOptionsModal()
{
	if (bBattleTransitionActive)
	{
		return;
	}
	EnsureHUD();

	float InitialLatencyMs = 0.0f;
	bool bInitialAssist = false;
	bool bInitialAuto = false;
	bool bInitialAudioBeatGuide = true;
	EAscendCinematicMode InitialAscendCinematicMode = EAscendCinematicMode::Full;
	int32 InitialMusicVolumePercent = UAscendantUserSettings::DefaultMusicVolumePercent;
	int32 InitialSfxVolumePercent = UAscendantUserSettings::DefaultSfxVolumePercent;

	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		InitialLatencyMs = UserSettings->GetInputLatencyOffsetMs();
		bInitialAssist = UserSettings->IsTimingAssistEnabled();
		bInitialAuto = UserSettings->IsAutoStrikeEnabled();
		bInitialAudioBeatGuide = UserSettings->IsAudioBeatGuideEnabled();
		InitialAscendCinematicMode = UserSettings->GetAscendCinematicMode();
		InitialMusicVolumePercent = UserSettings->GetMusicVolumePercent();
		InitialSfxVolumePercent = UserSettings->GetSfxVolumePercent();
	}

	OptionsModel.Open(
		InitialLatencyMs,
		bInitialAssist,
		bInitialAuto,
		bInitialAudioBeatGuide,
		InitialMusicVolumePercent,
		InitialSfxVolumePercent,
		InitialAscendCinematicMode,
		/*bInCanRetreatToCamp=*/false);

	ActiveModal = EActiveModal::Options;
	SetWorldPausedForModalOrTransition(true);
	UpdateMouseCursorForModalState();
	if (HUDWidget)
	{
		HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		HUDWidget->ShowOptions(OptionsModel);
	}
	PlayUISound(EBattleSoundCue::MenuConfirm);
}

void AFieldPlayerController::ApplyOptionsSettings()
{
	if (UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		UserSettings->SetInputLatencyOffsetMs(OptionsModel.GetLatencyOffsetMs());
		UserSettings->SetTimingAssistEnabled(OptionsModel.IsTimingAssistEnabled());
		UserSettings->SetAutoStrikeEnabled(OptionsModel.IsAutoStrikeEnabled());
		UserSettings->SetAudioBeatGuideEnabled(OptionsModel.IsAudioBeatGuideEnabled());
		UserSettings->SetAscendCinematicMode(OptionsModel.GetAscendCinematicMode());
		UserSettings->SetMusicVolumePercent(OptionsModel.GetMusicVolumePercent());
		UserSettings->SetSfxVolumePercent(OptionsModel.GetSfxVolumePercent());
		if (OptionsModel.IsDirty())
		{
			UserSettings->SaveSettings();
		}
	}
}

void AFieldPlayerController::CloseOptionsAndApply()
{
	ApplyOptionsSettings();
	ActiveModal = EActiveModal::None;
	if (HUDWidget)
	{
		HUDWidget->CloseModal();
	}
	SetWorldPausedForModalOrTransition(false);
	UpdateMouseCursorForModalState();
}

void AFieldPlayerController::OnOptions()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		ActiveModal = EActiveModal::Options;
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		return;
	}

	OpenOptionsModal();
}

double AFieldPlayerController::CurrentClockSeconds() const
{
	return FPlatformTime::Seconds();
}

void AFieldPlayerController::PlayUISound(EBattleSoundCue InCue)
{
	UWorld* World = GetWorld();
	if (!FApp::CanEverRenderAudio()
		|| GEngine == nullptr
		|| !GEngine->UseSound()
		|| World == nullptr
		|| World->GetAudioDeviceRaw() == nullptr)
	{
		return;
	}

	int32 SfxPercent = UAscendantUserSettings::DefaultSfxVolumePercent;
	if (ActiveModal == EActiveModal::Options || ActiveModal == EActiveModal::Calibration)
	{
		SfxPercent = OptionsModel.GetSfxVolumePercent();
	}
	else if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		SfxPercent = UserSettings->GetSfxVolumePercent();
	}

	const float SfxGain = static_cast<float>(SfxPercent) / 100.0f;
	if (SfxGain <= 0.0f)
	{
		return;
	}

	if (!CachedJuiceTheme)
	{
		static const TCHAR* JuicePackage = TEXT("/Game/Battle/Juice/DA_Juice_Default");
		static const TCHAR* JuiceObject = TEXT("/Game/Battle/Juice/DA_Juice_Default.DA_Juice_Default");
		if (FPackageName::DoesPackageExist(JuicePackage))
		{
			CachedJuiceTheme = LoadObject<UBattleJuiceTheme>(nullptr, JuiceObject);
		}
	}

	USoundBase* Sound = CachedJuiceTheme ? CachedJuiceTheme->ResolveSound(InCue) : nullptr;
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(World, Sound, FMath::Max(0.01f, 0.85f * SfxGain), 1.0f, 0.0f, nullptr, nullptr, true);
	}
}

void AFieldPlayerController::HandleCalibrationPulseCrossed(int32 InPulseIndex)
{
	(void)InPulseIndex;
	PlayUISound(EBattleSoundCue::CalibrationPulse);
}

void AFieldPlayerController::HandleCalibrationApplyClicked()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		HandleConfirm();
	}
}

void AFieldPlayerController::HandleOptionsIndexClicked(int32 InIndex)
{
	if (ActiveModal != EActiveModal::Options || !OptionsModel.IsRowEnabled(InIndex))
	{
		return;
	}
	OptionsModel.SelectIndex(InIndex);
	HandleConfirm();
}

void AFieldPlayerController::HandleCampTabClicked(int32 InTabIndex)
{
	if (ActiveModal != EActiveModal::Camp || InTabIndex < 0 || InTabIndex >= FBattleCampModel::NumTabs)
	{
		return;
	}
	const EBattleCampTab TargetTab = static_cast<EBattleCampTab>(InTabIndex);
	if (CampModel.GetActiveTab() != TargetTab)
	{
		CampModel.SetTab(TargetTab);
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void AFieldPlayerController::HandleCampRowClicked(int32 InRowIndex)
{
	if (ActiveModal != EActiveModal::Camp)
	{
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub)
	{
		return;
	}
	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractFieldCampaignCoreSpecs(Sub, Heroes, Catalog, Encounters, GearCatalog);

	const int32 PrevRow = CampModel.GetSelectedRow();
	CampModel.SelectRow(InRowIndex, Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
	const int32 SubCount = CampModel.GetSubOptionCount(CampModel.GetSelectedRow(), Sub->GetState(), Heroes, Catalog, GearCatalog);
	if (SubCount == 0 || PrevRow == InRowIndex)
	{
		HandleConfirm();
	}
	else
	{
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void AFieldPlayerController::HandleCampSubActionClicked(int32 InSubIndex)
{
	if (ActiveModal != EActiveModal::Camp)
	{
		return;
	}

	const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
	if (!Sub)
	{
		return;
	}
	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractFieldCampaignCoreSpecs(Sub, Heroes, Catalog, Encounters, GearCatalog);

	CampModel.SelectSubOption(InSubIndex, Sub->GetState(), Heroes, Catalog, GearCatalog);
	HandleConfirm();
}

void AFieldPlayerController::HandleCampCloseClicked()
{
	if (ActiveModal == EActiveModal::Camp)
	{
		HandleBack();
	}
}

void AFieldPlayerController::SwitchCampTab(int32 InDelta)
{
	if (ActiveModal != EActiveModal::Camp || InDelta == 0)
	{
		return;
	}
	const EBattleCampTab PrevTab = CampModel.GetActiveTab();
	CampModel.SwitchTab(InDelta);
	if (CampModel.GetActiveTab() != PrevTab)
	{
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void AFieldPlayerController::HandleConfirm()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		UBattleCalibrationWidget* CalibWidget = HUDWidget ? HUDWidget->GetCalibrationWidget() : nullptr;
		if (!CalibWidget)
		{
			return;
		}
		if (!CalibWidget->IsComplete())
		{
			const double NowSeconds = CurrentClockSeconds();
			CalibWidget->SetClock(NowSeconds);
			CalibWidget->RecordPress(NowSeconds);
			return;
		}

		if (CalibWidget->GetSelectedPostRunButton() == 0 && CalibWidget->GetCalibration().HasResult())
		{
			const float SuggestedMs = FMath::RoundToFloat(
				static_cast<float>(CalibWidget->GetCalibration().SuggestedOffsetSeconds() * 1000.0));
			OptionsModel.SetLatencyOffsetMs(SuggestedMs);
			ActiveModal = EActiveModal::Options;
			if (HUDWidget)
			{
				HUDWidget->ShowOptions(OptionsModel);
			}
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			CalibWidget->StartCalibration(CurrentClockSeconds());
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		const EBattleOptionRow SelectedRow = OptionsModel.GetSelectedRow();
		const EBattleOptionsAction Action = OptionsModel.Confirm();
		if (Action == EBattleOptionsAction::OpenCalibration)
		{
			ActiveModal = EActiveModal::Calibration;
			if (HUDWidget)
			{
				HUDWidget->ShowCalibration(CurrentClockSeconds());
			}
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else if (Action == EBattleOptionsAction::Close)
		{
			CloseOptionsAndApply();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			if (SelectedRow == EBattleOptionRow::TimingAssist
				|| SelectedRow == EBattleOptionRow::AutoStrike
				|| SelectedRow == EBattleOptionRow::AudioBeatGuide
				|| SelectedRow == EBattleOptionRow::AscendCinematics)
			{
				PlayUISound(EBattleSoundCue::MenuConfirm);
			}
			if (HUDWidget)
			{
				HUDWidget->ShowOptions(OptionsModel);
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
		if (!Sub)
		{
			return;
		}
		TArray<FHeroCampaignSpec> Heroes;
		TArray<FBattleItemSpec> Catalog;
		TArray<FEncounterCampaignSpec> Encounters;
		TArray<FBattleGearSpec> GearCatalog;
		ExtractFieldCampaignCoreSpecs(Sub, Heroes, Catalog, Encounters, GearCatalog);

		const FBattleCampAction Action = CampModel.Confirm(Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
		ExecuteCampAction(Action);
		return;
	}
}

void AFieldPlayerController::HandleBack()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		ActiveModal = EActiveModal::Options;
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const FBattleCampAction Action = CampModel.Back();
		ExecuteCampAction(Action);
	}
}

void AFieldPlayerController::OnNavigate(int32 InDeltaX, int32 InDeltaY)
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		if (UBattleCalibrationWidget* CalibWidget = HUDWidget ? HUDWidget->GetCalibrationWidget() : nullptr)
		{
			if (CalibWidget->IsComplete())
			{
				const int32 StepDelta = (InDeltaX != 0) ? InDeltaX : InDeltaY;
				if (StepDelta != 0)
				{
					const int32 PrevButton = CalibWidget->GetSelectedPostRunButton();
					CalibWidget->MovePostRunSelection(StepDelta);
					if (CalibWidget->GetSelectedPostRunButton() != PrevButton)
					{
						PlayUISound(EBattleSoundCue::MenuNavigate);
					}
				}
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem();
		if (!Sub)
		{
			return;
		}
		TArray<FHeroCampaignSpec> Heroes;
		TArray<FBattleItemSpec> Catalog;
		TArray<FEncounterCampaignSpec> Encounters;
		TArray<FBattleGearSpec> GearCatalog;
		ExtractFieldCampaignCoreSpecs(Sub, Heroes, Catalog, Encounters, GearCatalog);

		bool bChanged = false;
		if (InDeltaY != 0)
		{
			const int32 PrevRow = CampModel.GetSelectedRow();
			const int32 PrevSub = CampModel.GetSelectedSubIndex();
			CampModel.MoveRow(InDeltaY, Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			bChanged = (CampModel.GetSelectedRow() != PrevRow) || (CampModel.GetSelectedSubIndex() != PrevSub);
		}
		else if (InDeltaX != 0)
		{
			const int32 PrevSub = CampModel.GetSelectedSubIndex();
			CampModel.MoveSubOption(InDeltaX, Sub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			bChanged = (CampModel.GetSelectedSubIndex() != PrevSub);
		}

		if (bChanged)
		{
			PlayUISound(EBattleSoundCue::MenuNavigate);
			RefreshCampModal();
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		bool bChanged = false;
		if (InDeltaY != 0)
		{
			const int32 PrevIndex = OptionsModel.GetSelectedIndex();
			OptionsModel.MoveSelection(InDeltaY);
			bChanged = (OptionsModel.GetSelectedIndex() != PrevIndex);
		}
		else if (InDeltaX != 0)
		{
			const bool bPrevAssist = OptionsModel.IsTimingAssistEnabled();
			const bool bPrevAuto = OptionsModel.IsAutoStrikeEnabled();
			const bool bPrevBeatGuide = OptionsModel.IsAudioBeatGuideEnabled();
			const EAscendCinematicMode PrevCineMode = OptionsModel.GetAscendCinematicMode();
			const int32 PrevMusic = OptionsModel.GetMusicVolumePercent();
			const int32 PrevSfx = OptionsModel.GetSfxVolumePercent();
			const float PrevLatency = OptionsModel.GetLatencyOffsetMs();

			OptionsModel.Adjust(InDeltaX);
			bChanged = (OptionsModel.IsTimingAssistEnabled() != bPrevAssist)
				|| (OptionsModel.IsAutoStrikeEnabled() != bPrevAuto)
				|| (OptionsModel.IsAudioBeatGuideEnabled() != bPrevBeatGuide)
				|| (OptionsModel.GetAscendCinematicMode() != PrevCineMode)
				|| (OptionsModel.GetMusicVolumePercent() != PrevMusic)
				|| (OptionsModel.GetSfxVolumePercent() != PrevSfx)
				|| !FMath::IsNearlyEqual(OptionsModel.GetLatencyOffsetMs(), PrevLatency, 1e-3f);
		}
		if (bChanged)
		{
			PlayUISound(EBattleSoundCue::MenuNavigate);
		}
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
	}
}

void AFieldPlayerController::OnMove(const FInputActionValue& InValue)
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}
	const FVector2D MoveAxis = InValue.Get<FVector2D>();
	if (MoveAxis.IsNearlyZero())
	{
		return;
	}

	const FRotator YawRot(0.0, GetControlRotation().Yaw, 0.0);
	const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	ControlledPawn->AddMovementInput(ForwardDir, MoveAxis.Y);
	ControlledPawn->AddMovementInput(RightDir, MoveAxis.X);
}

void AFieldPlayerController::OnLook(const FInputActionValue& InValue)
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	const FVector2D LookAxis = InValue.Get<FVector2D>();
	if (!LookAxis.IsNearlyZero())
	{
		AddYawInput(LookAxis.X);
		AddPitchInput(LookAxis.Y);
	}
}

void AFieldPlayerController::OnLookStick(const FInputActionValue& InValue)
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	const FVector2D StickAxis = InValue.Get<FVector2D>();
	if (StickAxis.IsNearlyZero())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const float DeltaTime = World ? FMath::Max(0.0f, World->GetDeltaSeconds()) : 0.0f;
	if (DeltaTime <= 0.0f)
	{
		return;
	}
	AddYawInput(StickAxis.X * DeltaTime * StickLookYawRate);
	AddPitchInput(StickAxis.Y * DeltaTime * StickLookPitchRate);
}

void AFieldPlayerController::OnSprintStarted()
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive)
	{
		return;
	}
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetSprinting(true);
	}
}

void AFieldPlayerController::OnSprintEnded()
{
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetSprinting(false);
	}
}

void AFieldPlayerController::OnInteractInput()
{
	if (ActiveModal != EActiveModal::None || bBattleTransitionActive || LastModalInputFrame == GFrameCounter)
	{
		return;
	}
	LastModalInputFrame = GFrameCounter;
	HandleInteract();
}

void AFieldPlayerController::OnOpenCampInput()
{
	if (bBattleTransitionActive || LastModalInputFrame == GFrameCounter)
	{
		return;
	}
	if (ActiveModal == EActiveModal::None)
	{
		LastModalInputFrame = GFrameCounter;
		OpenCampModal();
	}
	else if (ActiveModal == EActiveModal::Camp)
	{
		LastModalInputFrame = GFrameCounter;
		CloseCampModal();
		PlayUISound(EBattleSoundCue::MenuBack);
	}
}

void AFieldPlayerController::OnOptionsInput()
{
	if (bBattleTransitionActive || ActiveModal == EActiveModal::Camp || LastModalInputFrame == GFrameCounter)
	{
		return;
	}
	LastModalInputFrame = GFrameCounter;
	OnOptions();
}

void AFieldPlayerController::OnConfirmInput()
{
	if (ActiveModal == EActiveModal::None || LastModalInputFrame == GFrameCounter)
	{
		return;
	}
	LastModalInputFrame = GFrameCounter;
	HandleConfirm();
}

void AFieldPlayerController::OnCancelInput()
{
	if (ActiveModal == EActiveModal::None || LastModalInputFrame == GFrameCounter)
	{
		return;
	}
	LastModalInputFrame = GFrameCounter;
	HandleBack();
}

void AFieldPlayerController::OnNavigateUp()
{
	OnNavigate(0, -1);
}

void AFieldPlayerController::OnNavigateDown()
{
	OnNavigate(0, 1);
}

void AFieldPlayerController::OnNavigateLeft()
{
	OnNavigate(-1, 0);
}

void AFieldPlayerController::OnNavigateRight()
{
	OnNavigate(1, 0);
}

void AFieldPlayerController::OnCampPrevTab()
{
	SwitchCampTab(-1);
}

void AFieldPlayerController::OnCampNextTab()
{
	SwitchCampTab(1);
}
