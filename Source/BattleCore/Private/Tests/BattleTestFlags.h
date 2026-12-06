#pragma once

#include "Misc/AutomationTest.h"

// ClientContext is required: tests run headless via `UnrealEditor-Cmd -game`.
#define BATTLECORE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
