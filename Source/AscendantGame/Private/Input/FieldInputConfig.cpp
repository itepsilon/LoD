#include "Input/FieldInputConfig.h"
#include "Input/AscendantInputSettings.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "UObject/Package.h"

namespace
{
	UInputAction* MakeFieldPressedAction(UObject* InActionOuter, const TCHAR* InActionName)
	{
		UInputAction* Action = NewObject<UInputAction>(InActionOuter, InActionName);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bConsumeInput = false;
		UInputTriggerPressed* PressedTrigger = NewObject<UInputTriggerPressed>(Action);
		Action->Triggers.Add(PressedTrigger);
		return Action;
	}

	UInputAction* MakeFieldHoldAction(UObject* InActionOuter, const TCHAR* InActionName, EInputActionValueType InValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(InActionOuter, InActionName);
		Action->ValueType = InValueType;
		Action->bConsumeInput = false;
		return Action;
	}

	void MapFieldKeys(UInputMappingContext& InContext, const UInputAction* InAction, const TArray<FKey>& InKeys)
	{
		for (const FKey& Key : InKeys)
		{
			if (Key.IsValid())
			{
				InContext.MapKey(InAction, Key);
			}
		}
	}

	void AddSwizzleYXZ(UInputMappingContext& InContext, FEnhancedActionKeyMapping& InMapping)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(&InContext);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		InMapping.Modifiers.Add(Swizzle);
	}

	void AddNegateAll(UInputMappingContext& InContext, FEnhancedActionKeyMapping& InMapping)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(&InContext);
		Negate->bX = true;
		Negate->bY = true;
		Negate->bZ = true;
		InMapping.Modifiers.Add(Negate);
	}

	void AddRadialDeadZone(UInputMappingContext& InContext, FEnhancedActionKeyMapping& InMapping, float InLowerThreshold = 0.2f)
	{
		UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(&InContext);
		DeadZone->LowerThreshold = InLowerThreshold;
		DeadZone->UpperThreshold = 1.0f;
		DeadZone->Type = EDeadZoneType::Radial;
		InMapping.Modifiers.Add(DeadZone);
	}
}

UFieldInputConfig* UFieldInputConfig::Create(UObject* InOuter, const UAscendantInputSettings& InSettings)
{
	UObject* EffectiveOuter = InOuter ? InOuter : GetTransientPackage();
	UFieldInputConfig* Config = NewObject<UFieldInputConfig>(EffectiveOuter);

	Config->Move = MakeFieldHoldAction(Config, TEXT("IA_Field_Move"), EInputActionValueType::Axis2D);
	Config->Move->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
	Config->Look = MakeFieldHoldAction(Config, TEXT("IA_Field_Look"), EInputActionValueType::Axis2D);
	Config->LookStick = MakeFieldHoldAction(Config, TEXT("IA_Field_LookStick"), EInputActionValueType::Axis2D);
	Config->Sprint = MakeFieldHoldAction(Config, TEXT("IA_Field_Sprint"), EInputActionValueType::Boolean);

	Config->Interact = MakeFieldPressedAction(Config, TEXT("IA_Field_Interact"));
	Config->OpenCamp = MakeFieldPressedAction(Config, TEXT("IA_Field_OpenCamp"));
	Config->OpenOptions = MakeFieldPressedAction(Config, TEXT("IA_Field_OpenOptions"));

	Config->Confirm = MakeFieldPressedAction(Config, TEXT("IA_Field_Confirm"));
	Config->Cancel = MakeFieldPressedAction(Config, TEXT("IA_Field_Cancel"));
	Config->NavigateUp = MakeFieldPressedAction(Config, TEXT("IA_Field_NavigateUp"));
	Config->NavigateDown = MakeFieldPressedAction(Config, TEXT("IA_Field_NavigateDown"));
	Config->NavigateLeft = MakeFieldPressedAction(Config, TEXT("IA_Field_NavigateLeft"));
	Config->NavigateRight = MakeFieldPressedAction(Config, TEXT("IA_Field_NavigateRight"));

	Config->Context = NewObject<UInputMappingContext>(Config, TEXT("IMC_Field"));
	UInputMappingContext& ContextRef = *Config->Context;

	// Move: +Y forward (W/Up), -Y back (S/Down), +X right (D/Right), -X left (A/Left), Gamepad_Left2D
	AddSwizzleYXZ(ContextRef, ContextRef.MapKey(Config->Move, EKeys::W));
	{
		FEnhancedActionKeyMapping& Backward = ContextRef.MapKey(Config->Move, EKeys::S);
		AddSwizzleYXZ(ContextRef, Backward);
		AddNegateAll(ContextRef, Backward);
	}
	ContextRef.MapKey(Config->Move, EKeys::D);
	AddNegateAll(ContextRef, ContextRef.MapKey(Config->Move, EKeys::A));

	AddSwizzleYXZ(ContextRef, ContextRef.MapKey(Config->Move, EKeys::Up));
	{
		FEnhancedActionKeyMapping& BackwardArrow = ContextRef.MapKey(Config->Move, EKeys::Down);
		AddSwizzleYXZ(ContextRef, BackwardArrow);
		AddNegateAll(ContextRef, BackwardArrow);
	}
	ContextRef.MapKey(Config->Move, EKeys::Right);
	AddNegateAll(ContextRef, ContextRef.MapKey(Config->Move, EKeys::Left));
	AddRadialDeadZone(ContextRef, ContextRef.MapKey(Config->Move, EKeys::Gamepad_Left2D));

	// Look: Mouse2D (per-frame pixel delta) + Gamepad_Right2D (continuous stick deflection via LookStick)
	ContextRef.MapKey(Config->Look, EKeys::Mouse2D);
	AddRadialDeadZone(ContextRef, ContextRef.MapKey(Config->LookStick, EKeys::Gamepad_Right2D));

	// Sprint: hold LeftShift / Gamepad_LeftShoulder
	ContextRef.MapKey(Config->Sprint, EKeys::LeftShift);
	ContextRef.MapKey(Config->Sprint, EKeys::Gamepad_LeftShoulder);

	// Exploration actions
	ContextRef.MapKey(Config->Interact, EKeys::E);
	ContextRef.MapKey(Config->Interact, EKeys::Enter);
	ContextRef.MapKey(Config->Interact, EKeys::Gamepad_FaceButton_Bottom);

	ContextRef.MapKey(Config->OpenCamp, EKeys::Tab);
	ContextRef.MapKey(Config->OpenCamp, EKeys::M);
	ContextRef.MapKey(Config->OpenCamp, EKeys::Gamepad_FaceButton_Top);

	ContextRef.MapKey(Config->OpenOptions, EKeys::Escape);
	ContextRef.MapKey(Config->OpenOptions, EKeys::Gamepad_Special_Right);

	// Modal navigation & actions mirroring UBattleInputConfig
	MapFieldKeys(ContextRef, Config->Confirm, InSettings.ConfirmKeys);
	MapFieldKeys(ContextRef, Config->Cancel, InSettings.CancelKeys);
	MapFieldKeys(ContextRef, Config->NavigateUp, InSettings.NavigateUpKeys);
	MapFieldKeys(ContextRef, Config->NavigateDown, InSettings.NavigateDownKeys);
	MapFieldKeys(ContextRef, Config->NavigateLeft, InSettings.NavigateLeftKeys);
	MapFieldKeys(ContextRef, Config->NavigateRight, InSettings.NavigateRightKeys);

	return Config;
}
