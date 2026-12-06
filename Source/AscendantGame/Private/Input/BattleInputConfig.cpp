#include "Input/BattleInputConfig.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputTriggers.h"
#include "UObject/Package.h"
#include "Input/AscendantInputSettings.h"

namespace
{
	UInputAction* MakeBooleanPressedAction(UObject* ActionOuter, const TCHAR* ActionName)
	{
		UInputAction* Action = NewObject<UInputAction>(ActionOuter, ActionName);
		Action->ValueType = EInputActionValueType::Boolean;
		// Strike and Confirm share SpaceBar / Gamepad_FaceButton_Bottom; neither may swallow the other.
		Action->bConsumeInput = false;
		UInputTriggerPressed* PressedTrigger = NewObject<UInputTriggerPressed>(Action);
		Action->Triggers.Add(PressedTrigger);
		return Action;
	}

	void MapKeysForAction(UInputMappingContext& MappingContext, const UInputAction* Action, const TArray<FKey>& Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (Key.IsValid())
			{
				MappingContext.MapKey(Action, Key);
			}
		}
	}
}

UBattleInputConfig* UBattleInputConfig::Create(UObject* Outer, const UAscendantInputSettings& Settings)
{
	UObject* EffectiveOuter = Outer ? Outer : GetTransientPackage();
	UBattleInputConfig* Config = NewObject<UBattleInputConfig>(EffectiveOuter);

	Config->Strike = MakeBooleanPressedAction(Config, TEXT("IA_Battle_Strike"));
	Config->Confirm = MakeBooleanPressedAction(Config, TEXT("IA_Battle_Confirm"));
	Config->Cancel = MakeBooleanPressedAction(Config, TEXT("IA_Battle_Cancel"));
	Config->NavigateUp = MakeBooleanPressedAction(Config, TEXT("IA_Battle_NavigateUp"));
	Config->NavigateDown = MakeBooleanPressedAction(Config, TEXT("IA_Battle_NavigateDown"));
	Config->NavigateLeft = MakeBooleanPressedAction(Config, TEXT("IA_Battle_NavigateLeft"));
	Config->NavigateRight = MakeBooleanPressedAction(Config, TEXT("IA_Battle_NavigateRight"));
	Config->Options = MakeBooleanPressedAction(Config, TEXT("IA_Battle_Options"));

	Config->Context = NewObject<UInputMappingContext>(Config, TEXT("IMC_Battle"));
	MapKeysForAction(*Config->Context, Config->Strike, Settings.StrikeKeys);
	MapKeysForAction(*Config->Context, Config->Confirm, Settings.ConfirmKeys);
	MapKeysForAction(*Config->Context, Config->Cancel, Settings.CancelKeys);
	MapKeysForAction(*Config->Context, Config->NavigateUp, Settings.NavigateUpKeys);
	MapKeysForAction(*Config->Context, Config->NavigateDown, Settings.NavigateDownKeys);
	MapKeysForAction(*Config->Context, Config->NavigateLeft, Settings.NavigateLeftKeys);
	MapKeysForAction(*Config->Context, Config->NavigateRight, Settings.NavigateRightKeys);
	MapKeysForAction(*Config->Context, Config->Options, Settings.OptionsKeys);

	return Config;
}
