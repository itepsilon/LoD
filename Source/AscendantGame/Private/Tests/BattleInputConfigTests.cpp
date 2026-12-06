#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputTriggers.h"
#include "UObject/Package.h"
#include "Input/AscendantInputSettings.h"
#include "Input/BattleInputConfig.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	bool HasKeyboardAndGamepadKey(const TArray<FKey>& Keys)
	{
		bool bHasKeyboard = false;
		bool bHasGamepad = false;
		for (const FKey& Key : Keys)
		{
			if (!Key.IsValid())
			{
				continue;
			}
			if (Key.IsGamepadKey())
			{
				bHasGamepad = true;
			}
			else if (!Key.IsMouseButton() && !Key.IsTouch())
			{
				bHasKeyboard = true;
			}
		}
		return bHasKeyboard && bHasGamepad;
	}
}

BEGIN_DEFINE_SPEC(FBattleInputConfigSpec, "Ascendant.Game.Input.Config", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleInputConfigSpec)

void FBattleInputConfigSpec::Define()
{
	Describe(TEXT("UAscendantInputSettings"), [this]()
	{
		It(TEXT("provides at least one keyboard key and one gamepad key for every action"), [this]()
		{
			const UAscendantInputSettings* Settings = GetDefault<UAscendantInputSettings>();
			TestNotNull(TEXT("Settings CDO exists"), Settings);
			if (!Settings)
			{
				return;
			}

			TestTrue(TEXT("Strike has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->StrikeKeys));
			TestTrue(TEXT("Confirm has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->ConfirmKeys));
			TestTrue(TEXT("Cancel has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->CancelKeys));
			TestTrue(TEXT("NavigateUp has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->NavigateUpKeys));
			TestTrue(TEXT("NavigateDown has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->NavigateDownKeys));
			TestTrue(TEXT("NavigateLeft has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->NavigateLeftKeys));
			TestTrue(TEXT("NavigateRight has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->NavigateRightKeys));
			TestTrue(TEXT("Options has keyboard and gamepad"), HasKeyboardAndGamepadKey(Settings->OptionsKeys));
		});
	});

	Describe(TEXT("UBattleInputConfig"), [this]()
	{
		It(TEXT("creates eight boolean Pressed actions and maps every configured key"), [this]()
		{
			const UAscendantInputSettings* Settings = GetDefault<UAscendantInputSettings>();
			TestNotNull(TEXT("Settings CDO exists"), Settings);
			if (!Settings)
			{
				return;
			}

			UBattleInputConfig* Config = UBattleInputConfig::Create(GetTransientPackage(), *Settings);
			TestNotNull(TEXT("Config created"), Config);
			if (!Config)
			{
				return;
			}

			TestNotNull(TEXT("Context created"), Config->Context.Get());
			if (!Config->Context)
			{
				return;
			}

			const TArray<UInputAction*> Actions = {
				Config->Strike.Get(),
				Config->Confirm.Get(),
				Config->Cancel.Get(),
				Config->NavigateUp.Get(),
				Config->NavigateDown.Get(),
				Config->NavigateLeft.Get(),
				Config->NavigateRight.Get(),
				Config->Options.Get()
			};

			for (int32 Index = 0; Index < Actions.Num(); ++Index)
			{
				const UInputAction* Action = Actions[Index];
				TestNotNull(*FString::Printf(TEXT("Action %d non-null"), Index), Action);
				if (!Action)
				{
					continue;
				}
				TestEqual(*FString::Printf(TEXT("Action %d is Boolean"), Index), Action->ValueType, EInputActionValueType::Boolean);
				TestFalse(*FString::Printf(TEXT("Action %d does not swallow shared keys"), Index), Action->bConsumeInput);
				TestEqual(*FString::Printf(TEXT("Action %d has Pressed trigger"), Index), Action->Triggers.Num(), 1);
				if (Action->Triggers.Num() == 1)
				{
					TestNotNull(*FString::Printf(TEXT("Action %d trigger is UInputTriggerPressed"), Index), Cast<UInputTriggerPressed>(Action->Triggers[0].Get()));
				}
				TestTrue(*FString::Printf(TEXT("Action %d mapped in context"), Index), Config->Context->HasMappingForInputAction(Action));
			}

			const int32 ExpectedMappings =
				Settings->StrikeKeys.Num() +
				Settings->ConfirmKeys.Num() +
				Settings->CancelKeys.Num() +
				Settings->NavigateUpKeys.Num() +
				Settings->NavigateDownKeys.Num() +
				Settings->NavigateLeftKeys.Num() +
				Settings->NavigateRightKeys.Num() +
				Settings->OptionsKeys.Num();

			TestEqual(TEXT("Total mapping count matches configured keys"), Config->Context->GetMappings().Num(), ExpectedMappings);
		});

		It(TEXT("honors custom settings with a single configured key"), [this]()
		{
			UAscendantInputSettings* Custom = NewObject<UAscendantInputSettings>(GetTransientPackage());
			Custom->StrikeKeys = { EKeys::F };
			Custom->ConfirmKeys.Empty();
			Custom->CancelKeys.Empty();
			Custom->NavigateUpKeys.Empty();
			Custom->NavigateDownKeys.Empty();
			Custom->NavigateLeftKeys.Empty();
			Custom->NavigateRightKeys.Empty();
			Custom->OptionsKeys.Empty();

			UBattleInputConfig* Config = UBattleInputConfig::Create(GetTransientPackage(), *Custom);
			TestNotNull(TEXT("Config created"), Config);
			if (!Config || !Config->Context)
			{
				return;
			}

			const TArray<FEnhancedActionKeyMapping>& Mappings = Config->Context->GetMappings();
			TestEqual(TEXT("Exactly one mapping"), Mappings.Num(), 1);
			if (Mappings.Num() == 1)
			{
				TestEqual(TEXT("Mapped action is Strike"), Mappings[0].Action.Get(), static_cast<const UInputAction*>(Config->Strike.Get()));
				TestEqual(TEXT("Mapped key is F"), Mappings[0].Key, EKeys::F);
			}
			TestFalse(TEXT("Confirm unmapped when key list is empty"), Config->Context->HasMappingForInputAction(Config->Confirm));
		});
	});
}

#endif
