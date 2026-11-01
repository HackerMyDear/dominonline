// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMainMenuTest,
	"Dominonline.MainMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoMainMenuTest::RunTest(const FString& Parameters)
{
	UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>();
	TestNotNull(TEXT("Main menu widget constructs safely"), Menu);
	if (!Menu)
	{
		return false;
	}

	TestEqual(TEXT("Fallback menu exposes its six explicit computer, online, LAN, and utility routes"), Menu->GetPrimaryActionCount(), 6);
	TestFalse(TEXT("Main menu starts on the root panel"), Menu->IsShowingSubPanel());
	TestTrue(TEXT("Main menu panel state starts empty"), Menu->GetLastPanelName().IsEmpty());
	return true;
}

#endif
