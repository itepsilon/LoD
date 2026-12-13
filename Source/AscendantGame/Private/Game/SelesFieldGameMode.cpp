#include "Game/SelesFieldGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/SelesVillageStage.h"
#include "Game/FieldPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	void PositionHeroAtVillageSpawn(AController* InController)
	{
		if (!InController)
		{
			return;
		}
		if (APawn* Pawn = InController->GetPawn())
		{
			const float SpawnYaw = FSelesVillageLayout::GetVillageSpawnYaw();
			Pawn->SetActorLocationAndRotation(
				FSelesVillageLayout::GetVillageSpawnLocation(),
				FRotator(0.0, SpawnYaw, 0.0),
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
			InController->SetControlRotation(FRotator(-12.0, SpawnYaw, 0.0));
		}
	}
}

ASelesFieldGameMode::ASelesFieldGameMode()
{
	DefaultPawnClass = AFieldHeroCharacter::StaticClass();
	PlayerControllerClass = AFieldPlayerController::StaticClass();
}

void ASelesFieldGameMode::StartPlay()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		Super::StartPlay();
		return;
	}

	Layout = FSelesVillageLayout::BuildSelesAftermath();

	Stage = nullptr;
	for (TActorIterator<ASelesVillageStage> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			Stage = *It;
			break;
		}
	}
	if (!IsValid(Stage))
	{
		Stage = World->SpawnActor<ASelesVillageStage>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (Stage)
	{
		Stage->BuildFromLayout(Layout);
	}

	// Position any already-possessed pawns before BeginPlay so Controller::BeginPlay reads the Seles spawn state.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		PositionHeroAtVillageSpawn(It->Get());
	}

	Super::StartPlay();

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		PositionHeroAtVillageSpawn(PC);
		if (AFieldPlayerController* FieldPC = Cast<AFieldPlayerController>(PC))
		{
			FieldPC->SyncArrivalFromGameMode();
		}
	}
}

void ASelesFieldGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer)
	{
		return;
	}

	Super::RestartPlayer(NewPlayer);

	if (!NewPlayer->GetPawn())
	{
		const FTransform SpawnTransform(
			FRotator(0.0, FSelesVillageLayout::GetVillageSpawnYaw(), 0.0),
			FSelesVillageLayout::GetVillageSpawnLocation());
		RestartPlayerAtTransform(NewPlayer, SpawnTransform);
	}

	PositionHeroAtVillageSpawn(NewPlayer);
}
