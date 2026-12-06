#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Battle/BattleDirector.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattlePopupLayerWidget.h"
#include "UI/BattlePopupQueue.h"
#include "UI/BattleText.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedPopupTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}

			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}

			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedPopupTestWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				World->RemoveFromRoot();
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattlePopupQueueSpec, "Ascendant.Game.UI.PopupQueue", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattlePopupQueueSpec)

void FBattlePopupQueueSpec::Define()
{
	Describe(TEXT("FBattlePopupQueue"), [this]()
	{
		It(TEXT("assigns lifetimes per style and expires popups in Tick"), [this]()
		{
			FBattlePopupQueue Queue;
			Queue.Add(FText::AsNumber(1), FVector::ZeroVector, EBattlePopupStyle::Perfect);
			Queue.Add(FText::AsNumber(2), FVector::ZeroVector, EBattlePopupStyle::Damage);
			Queue.Add(FText::AsNumber(3), FVector::ZeroVector, EBattlePopupStyle::Mastery);

			TestEqual(TEXT("Three popups queued"), Queue.GetPopups().Num(), 3);
			if (Queue.GetPopups().Num() == 3)
			{
				TestNearlyEqual(TEXT("Perfect lifetime is 0x8 s"), Queue.GetPopups()[0].Lifetime, 0.8f, 1e-4f);
				TestNearlyEqual(TEXT("Damage lifetime is 1x0 s"), Queue.GetPopups()[1].Lifetime, 1.0f, 1e-4f);
				TestNearlyEqual(TEXT("Mastery lifetime is 1x6 s"), Queue.GetPopups()[2].Lifetime, 1.6f, 1e-4f);
			}

			Queue.Tick(0.85f);
			TestEqual(TEXT("Perfect expired after 0x85 s"), Queue.GetPopups().Num(), 2);

			Queue.Tick(0.20f);
			TestEqual(TEXT("Damage expired after 1x05 s total"), Queue.GetPopups().Num(), 1);
			if (Queue.GetPopups().Num() == 1)
			{
				TestEqual(TEXT("Mastery remains"), Queue.GetPopups()[0].Style, EBattlePopupStyle::Mastery);
			}

			Queue.Tick(0.60f);
			TestEqual(TEXT("All expired after 1x65 s total"), Queue.GetPopups().Num(), 0);

			FBattlePopupQueue AllStyles;
			AllStyles.Add(FText::AsNumber(1), FVector::ZeroVector, EBattlePopupStyle::Good);
			AllStyles.Add(FText::AsNumber(2), FVector::ZeroVector, EBattlePopupStyle::Miss);
			AllStyles.Add(FText::AsNumber(3), FVector::ZeroVector, EBattlePopupStyle::Counter);
			AllStyles.Add(FText::AsNumber(4), FVector::ZeroVector, EBattlePopupStyle::DialHit);
			AllStyles.Add(FText::AsNumber(5), FVector::ZeroVector, EBattlePopupStyle::Heal);
			AllStyles.Add(FText::AsNumber(6), FVector::ZeroVector, EBattlePopupStyle::PowerUp);
			if (AllStyles.GetPopups().Num() == 6)
			{
				TestNearlyEqual(TEXT("Good lifetime is 0x8 s"), AllStyles.GetPopups()[0].Lifetime, 0.8f, 1e-4f);
				TestNearlyEqual(TEXT("Miss lifetime is 0x8 s"), AllStyles.GetPopups()[1].Lifetime, 0.8f, 1e-4f);
				TestNearlyEqual(TEXT("Counter lifetime is 0x8 s"), AllStyles.GetPopups()[2].Lifetime, 0.8f, 1e-4f);
				TestNearlyEqual(TEXT("DialHit lifetime is 0x8 s"), AllStyles.GetPopups()[3].Lifetime, 0.8f, 1e-4f);
				TestNearlyEqual(TEXT("Heal lifetime is 1x0 s"), AllStyles.GetPopups()[4].Lifetime, 1.0f, 1e-4f);
				TestNearlyEqual(TEXT("PowerUp lifetime is 1x0 s"), AllStyles.GetPopups()[5].Lifetime, 1.0f, 1e-4f);
			}
		});

		It(TEXT("caps active popups at MaxPopups by dropping the oldest entries"), [this]()
		{
			FBattlePopupQueue Queue;
			const int32 TotalAdded = FBattlePopupQueue::MaxPopups + 3;
			for (int32 Index = 0; Index < TotalAdded; ++Index)
			{
				Queue.Add(FText::AsNumber(Index), FVector(static_cast<double>(Index), 0.0, 0.0), EBattlePopupStyle::Damage);
			}

			TestEqual(TEXT("Count capped at MaxPopups"), Queue.GetPopups().Num(), FBattlePopupQueue::MaxPopups);
			if (Queue.GetPopups().Num() == FBattlePopupQueue::MaxPopups)
			{
				TestEqual(TEXT("Oldest three dropped so first remaining is index 3"),
					Queue.GetPopups()[0].Text.ToString(), FText::AsNumber(3).ToString());
				TestEqual(TEXT("Newest entry is at tail"),
					Queue.GetPopups().Last().Text.ToString(), FText::AsNumber(TotalAdded - 1).ToString());
			}
		});

		It(TEXT("computes eased RiseOffset up to 60 px and holds Opacity at 1 until 70 percent lifetime"), [this]()
		{
			FBattlePopup Popup;
			Popup.Lifetime = 1.0f;

			Popup.Age = 0.0f;
			const float RiseStart = FBattlePopupQueue::RiseOffset(Popup);
			TestNearlyEqual(TEXT("RiseOffset starts at zero"), RiseStart, 0.0f, 1e-4f);
			TestNearlyEqual(TEXT("Opacity starts at one"), FBattlePopupQueue::Opacity(Popup), 1.0f, 1e-4f);

			Popup.Age = 0.5f;
			const float RiseMid = FBattlePopupQueue::RiseOffset(Popup);
			TestTrue(TEXT("RiseOffset increases over time"), RiseMid > RiseStart && RiseMid <= 60.0f);
			TestNearlyEqual(TEXT("Opacity still one at 50 percent"), FBattlePopupQueue::Opacity(Popup), 1.0f, 1e-4f);

			Popup.Age = 0.7f;
			TestNearlyEqual(TEXT("Opacity still one at 70 percent"), FBattlePopupQueue::Opacity(Popup), 1.0f, 1e-4f);

			Popup.Age = 0.85f;
			TestNearlyEqual(TEXT("Opacity fades linearly to 0x5 at 85 percent"), FBattlePopupQueue::Opacity(Popup), 0.5f, 1e-3f);

			Popup.Age = 1.0f;
			const float RiseEnd = FBattlePopupQueue::RiseOffset(Popup);
			TestTrue(TEXT("RiseOffset bounded by 60 px at lifetime end"), RiseEnd >= RiseMid && RiseEnd <= 60.0f + 1e-4f);
			TestNearlyEqual(TEXT("Opacity reaches zero at lifetime end"), FBattlePopupQueue::Opacity(Popup), 0.0f, 1e-4f);
		});
	});

	Describe(TEXT("UBattlePopupLayerWidget and HUD popups"), [this]()
	{
		It(TEXT("constructs popup layer in HUD and handles combat events cleanly"), [this]()
		{
			FScopedPopupTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattlePopupLayerWidget* StandalonePopup = CreateWidget<UBattlePopupLayerWidget>(TestWorld.World, UBattlePopupLayerWidget::StaticClass());
			if (!TestNotNull(TEXT("Popup layer widget created"), StandalonePopup))
			{
				return;
			}
			TestFalse(TEXT("Popup layer non-focusable"), StandalonePopup->IsFocusable());
			TestTrue(TEXT("Popup layer has root"), StandalonePopup->WidgetTree != nullptr && StandalonePopup->WidgetTree->RootWidget != nullptr);
			StandalonePopup->AddPopup(BattleText::Get(TEXT("Result_Perfect")), FVector(100.0, 0.0, 120.0), EBattlePopupStyle::Perfect);

			UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World, UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("HUD created"), Hud) || !TestNotNull(TEXT("PopupLayer exists"), Hud->GetPopupLayer()))
			{
				return;
			}

			TestEqual(TEXT("PopupLayer has one child"), Hud->GetPopupLayer()->GetChildrenCount(), 1);
			UBattlePopupLayerWidget* HudPopupLayer = Cast<UBattlePopupLayerWidget>(Hud->GetPopupLayer()->GetChildAt(0));
			TestNotNull(TEXT("HudPopupLayer is UBattlePopupLayerWidget"), HudPopupLayer);

			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			double FakeNow = 10.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 7);
			Director->Encounter->Enemies[0]->BuffWeight = 1.0f;
			Director->Encounter->Enemies[0]->BasicWeight = 0.0f;
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = true;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });

			Hud->BindDirector(Director);
			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			constexpr float Dt = 1.0f / 30.0f;
			for (int32 Step = 0; Step < 240 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += Dt;
				TestWorld.Tick(Dt);
			}

			TestEqual(TEXT("Auto-play battle finished cleanly with HUD bound"), Director->GetFlowState(), EBattleFlowState::Finished);
			Hud->BindDirector(nullptr);
		});
	});
}

#endif
