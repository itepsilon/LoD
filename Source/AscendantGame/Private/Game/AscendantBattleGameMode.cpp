#include "Game/AscendantBattleGameMode.h"
#include "AscendantLog.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleDefinitions.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BattlePlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

AAscendantBattleGameMode::AAscendantBattleGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ABattlePlayerController::StaticClass();
	DefaultEncounter = TSoftObjectPtr<UBattleEncounterDefinition>(
		FSoftObjectPath(TEXT("/Game/Battle/Encounters/DA_Encounter_Prologue.DA_Encounter_Prologue")));
}

void AAscendantBattleGameMode::StartPlay()
{
	Super::StartPlay();

	// Normalize web-style '&' separators to Unreal's '?' option separator so both URL forms parse identically.
	FString NormalizedOptions = OptionsString;
	NormalizedOptions.ReplaceInline(TEXT("&"), TEXT("?"));

	if (UGameplayStatics::HasOption(NormalizedOptions, TEXT("NoBattle")))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<ABattleDirector> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			Director = *It;
			break;
		}
	}
	if (!IsValid(Director))
	{
		Director = World->SpawnActor<ABattleDirector>();
	}
	if (!Director)
	{
		return;
	}

	if (UGameplayStatics::HasOption(NormalizedOptions, TEXT("AutoPlay")))
	{
		const FString RawAuto = UGameplayStatics::ParseOption(NormalizedOptions, TEXT("AutoPlay"));
		Director->bAutoPlay = RawAuto.IsEmpty() || (RawAuto != TEXT("0") && !RawAuto.Equals(TEXT("false"), ESearchCase::IgnoreCase));
	}

	if (UGameplayStatics::HasOption(NormalizedOptions, TEXT("Seed")))
	{
		Director->SeedOverride = UGameplayStatics::GetIntOption(NormalizedOptions, TEXT("Seed"), INDEX_NONE);
	}

	Director->bUseCampaignState = !Director->bAutoPlay && !UGameplayStatics::HasOption(NormalizedOptions, TEXT("NoCampaign"));
	if (Director->bUseCampaignState)
	{
		if (const UGameInstance* GI = GetGameInstance())
		{
			if (const UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>())
			{
				if (const UBattleEncounterDefinition* ActiveEnc = Sub->GetActiveEncounterDefinition())
				{
					Director->Encounter = const_cast<UBattleEncounterDefinition*>(ActiveEnc);
				}
			}
		}
	}

	if (!Director->Encounter && !DefaultEncounter.IsNull())
	{
		const FString PackageName = DefaultEncounter.ToSoftObjectPath().GetLongPackageName();
		if (FPackageName::DoesPackageExist(PackageName))
		{
			Director->Encounter = DefaultEncounter.LoadSynchronous();
		}
		else
		{
			UE_LOG(LogAscendant, Warning, TEXT("AAscendantBattleGameMode: DefaultEncounter '%s' does not exist yet."), *PackageName);
		}
	}

	if (Director->Encounter)
	{
		Director->StartBattle();
	}
}

ABattleDirector* AAscendantBattleGameMode::GetDirector() const
{
	return Director;
}
