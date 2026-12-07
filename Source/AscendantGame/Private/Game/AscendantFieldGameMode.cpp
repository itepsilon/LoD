#include "Game/AscendantFieldGameMode.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldSanctumStage.h"
#include "Field/FieldShrineActor.h"
#include "Game/FieldPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AAscendantFieldGameMode::AAscendantFieldGameMode()
{
	DefaultPawnClass = AFieldHeroCharacter::StaticClass();
	PlayerControllerClass = AFieldPlayerController::StaticClass();
}

void AAscendantFieldGameMode::StartPlay()
{
	// Normalize web-style '&' separators to Unreal's '?' option separator so both URL forms parse identically.
	FString NormalizedOptions = OptionsString;
	NormalizedOptions.ReplaceInline(TEXT("&"), TEXT("?"));

	if (UGameplayStatics::HasOption(NormalizedOptions, TEXT("NoField")))
	{
		Super::StartPlay();
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		Super::StartPlay();
		return;
	}

	Layout = FFieldSanctumLayout::BuildSanctumApproach();

	const UGameInstance* GI = GetGameInstance();
	UAscendantCampaignSubsystem* Sub = GI ? GI->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr;

	// Resolve arrival transform & grace before BeginPlay so both early-spawned and late-spawned controllers share state.
	FVector ReturnLoc = FVector::ZeroVector;
	float ReturnYaw = 0.0f;
	float ReturnGrace = 0.0f;
	if (Sub && Sub->ConsumePendingFieldReturn(ReturnLoc, ReturnYaw, ReturnGrace))
	{
		InitialSpawnLocation = ReturnLoc;
		InitialSpawnYaw = ReturnYaw;
		InitialGraceSeconds = ReturnGrace;
		InitialThreatMeter = Sub->GetFieldState().ThreatMeter;
		bPendingArrivalFadeIn = true;
	}
	else if (Sub
		&& Sub->GetFieldState().bHasSavedFieldTransform
		&& FFieldSanctumLayout::IsLocationWithinPlayableBounds(Sub->GetFieldState().PlayerLocation))
	{
		InitialSpawnLocation = Sub->GetFieldState().PlayerLocation;
		InitialSpawnYaw = Sub->GetFieldState().PlayerYaw;
		InitialGraceSeconds = 1.0f;
		InitialThreatMeter = Sub->GetFieldState().ThreatMeter;
		bPendingArrivalFadeIn = true;
	}
	else
	{
		InitialSpawnLocation = FFieldSanctumLayout::GetShrineSpawnLocation();
		InitialSpawnYaw = FFieldSanctumLayout::GetShrineSpawnYaw();
		InitialGraceSeconds = 0.0f;
		InitialThreatMeter = 0.0f;
		bPendingArrivalFadeIn = false;
	}
	bHasUnconsumedArrivalState = true;

	// 1. Sanctum Stage
	for (TActorIterator<AFieldSanctumStage> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			Stage = *It;
			break;
		}
	}
	if (!IsValid(Stage))
	{
		Stage = World->SpawnActor<AFieldSanctumStage>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (Stage)
	{
		Stage->BuildFromLayout(Layout);
	}

	// 2. Sanctum Rest Shrine
	if (!IsValid(Shrine))
	{
		Shrine = World->SpawnActor<AFieldShrineActor>(FFieldSanctumLayout::GetShrineLocation(), FRotator::ZeroRotator);
	}

	// 3. Three Supply Reliquaries
	Reliquaries.Reset();
	Reliquaries.Reserve(Layout.Reliquaries.Num());
	for (const FFieldReliquarySpec& ReliquarySpec : Layout.Reliquaries)
	{
		AFieldReliquaryActor* Reliquary = World->SpawnActor<AFieldReliquaryActor>(
			ReliquarySpec.Location,
			FRotator(0.0, ReliquarySpec.YawDegrees, 0.0));
		if (Reliquary)
		{
			const bool bOpened = Sub ? Sub->HasOpenedReliquary(ReliquarySpec.ReliquaryId) : false;
			Reliquary->InitializeReliquary(ReliquarySpec, bOpened);
			Reliquaries.Add(Reliquary);
		}
	}

	// 4. Three Milestone Guardians
	Guardians.Reset();
	Guardians.Reserve(Layout.Guardians.Num());
	for (const FFieldGuardianSpec& GuardianSpec : Layout.Guardians)
	{
		AFieldGuardianActor* Guardian = World->SpawnActor<AFieldGuardianActor>(
			GuardianSpec.PatrolStart,
			FRotator::ZeroRotator);
		if (Guardian)
		{
			const bool bDefeated = Sub ? Sub->IsGuardianDefeated(GuardianSpec.GuardianId) : false;
			const bool bUnlocked = Sub ? Sub->IsEncounterIndexUnlocked(GuardianSpec.EncounterIndex) : (GuardianSpec.EncounterIndex == 0);
			Guardian->InitializeGuardian(GuardianSpec, bDefeated, bUnlocked);
			Guardians.Add(Guardian);
		}
	}

	auto PositionControllerPawn = [this](APlayerController* InPC)
	{
		if (!InPC)
		{
			return;
		}
		if (APawn* Pawn = InPC->GetPawn())
		{
			Pawn->SetActorLocationAndRotation(
				InitialSpawnLocation,
				FRotator(0.0, InitialSpawnYaw, 0.0),
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
			if (ACharacter* Char = Cast<ACharacter>(Pawn))
			{
				if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
				{
					MoveComp->StopMovementImmediately();
				}
			}
			InPC->SetControlRotation(FRotator(-10.0, InitialSpawnYaw, 0.0));
		}
	};

	// Position any already-possessed pawns before BeginPlay so Controller::BeginPlay reads the true spawn zone.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		PositionControllerPawn(It->Get());
	}

	Super::StartPlay();

	RefreshWorldActorsFromCampaign();

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		PositionControllerPawn(PC);
		if (AFieldPlayerController* FieldPC = Cast<AFieldPlayerController>(PC))
		{
			FieldPC->SyncArrivalFromGameMode();
		}
	}
}

void AAscendantFieldGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	if (!NewPlayer || !Stage)
	{
		return;
	}
	if (APawn* Pawn = NewPlayer->GetPawn())
	{
		Pawn->SetActorLocationAndRotation(
			InitialSpawnLocation,
			FRotator(0.0, InitialSpawnYaw, 0.0),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
		if (ACharacter* Char = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
			{
				MoveComp->StopMovementImmediately();
			}
		}
		NewPlayer->SetControlRotation(FRotator(-10.0, InitialSpawnYaw, 0.0));
	}
}

void AAscendantFieldGameMode::RefreshWorldActorsFromCampaign()
{
	const UGameInstance* GI = GetGameInstance();
	const UAscendantCampaignSubsystem* Sub = GI ? GI->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr;

	for (AFieldReliquaryActor* Reliquary : Reliquaries)
	{
		if (IsValid(Reliquary))
		{
			const bool bOpened = Sub ? Sub->HasOpenedReliquary(Reliquary->GetReliquaryId()) : false;
			Reliquary->SetOpenedState(bOpened);
		}
	}

	for (AFieldGuardianActor* Guardian : Guardians)
	{
		if (IsValid(Guardian))
		{
			const bool bDefeated = Sub ? Sub->IsGuardianDefeated(Guardian->GetGuardianId()) : false;
			const bool bUnlocked = Sub ? Sub->IsEncounterIndexUnlocked(Guardian->GetEncounterIndex()) : (Guardian->GetEncounterIndex() == 0);
			Guardian->SetDefeatedState(bDefeated);
			Guardian->SetUnlockedState(bUnlocked);
		}
	}
}

bool AAscendantFieldGameMode::ConsumeInitialArrivalState(float& OutThreatMeter, float& OutGraceSeconds, bool& bOutArrivalFadeIn)
{
	if (!bHasUnconsumedArrivalState)
	{
		return false;
	}
	OutThreatMeter = InitialThreatMeter;
	OutGraceSeconds = InitialGraceSeconds;
	bOutArrivalFadeIn = bPendingArrivalFadeIn;
	bHasUnconsumedArrivalState = false;
	return true;
}
