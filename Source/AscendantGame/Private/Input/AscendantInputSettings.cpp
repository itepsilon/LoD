#include "Input/AscendantInputSettings.h"

UAscendantInputSettings::UAscendantInputSettings()
{
	CategoryName = FName(TEXT("Game"));

	StrikeKeys = {
		EKeys::SpaceBar,
		EKeys::Enter,
		EKeys::Gamepad_FaceButton_Bottom
	};

	ConfirmKeys = {
		EKeys::Enter,
		EKeys::SpaceBar,
		EKeys::Gamepad_FaceButton_Bottom
	};

	CancelKeys = {
		EKeys::Escape,
		EKeys::BackSpace,
		EKeys::Gamepad_FaceButton_Right
	};

	NavigateUpKeys = {
		EKeys::Up,
		EKeys::W,
		EKeys::Gamepad_DPad_Up,
		EKeys::Gamepad_LeftStick_Up
	};

	NavigateDownKeys = {
		EKeys::Down,
		EKeys::S,
		EKeys::Gamepad_DPad_Down,
		EKeys::Gamepad_LeftStick_Down
	};

	NavigateLeftKeys = {
		EKeys::Left,
		EKeys::A,
		EKeys::Gamepad_DPad_Left,
		EKeys::Gamepad_LeftStick_Left
	};

	NavigateRightKeys = {
		EKeys::Right,
		EKeys::D,
		EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_LeftStick_Right
	};

	OptionsKeys = {
		EKeys::Tab,
		EKeys::O,
		EKeys::Gamepad_Special_Right
	};
}
