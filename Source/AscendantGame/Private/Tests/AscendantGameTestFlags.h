#pragma once

#include "Misc/AutomationTest.h"

// ClientContext is required because automation tests run headless via `UnrealEditor-Cmd -game`.
#define ASCENDANT_GAME_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
