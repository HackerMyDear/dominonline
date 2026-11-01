#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineQASafety.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineQASafetyGateTest,
	"Dominonline.QA.ControlCenter.SafetyGates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominonlineQASafetyGateTest::RunTest(const FString&)
{
	TestTrue(TEXT("Local Standalone PIE controller may open the dashboard"),
		DominonlineQASafety::CanOpen(true, NM_Standalone, true, false));
	TestFalse(TEXT("Editor world without PIE is denied"),
		DominonlineQASafety::CanOpen(false, NM_Standalone, true, false));
	TestFalse(TEXT("Network client is denied"),
		DominonlineQASafety::CanOpen(true, NM_Client, true, false));
	TestFalse(TEXT("Listen server is denied"),
		DominonlineQASafety::CanOpen(true, NM_ListenServer, true, false));
	TestFalse(TEXT("Non-local controller is denied"),
		DominonlineQASafety::CanOpen(true, NM_Standalone, false, false));
	TestFalse(TEXT("Shipping build is denied"),
		DominonlineQASafety::CanOpen(true, NM_Standalone, true, true));

	TestTrue(TEXT("Initial-13 local simulator is available in safe Standalone PIE without an account"),
		DominonlineQASafety::CanRunInitial13Simulation(true, false));
	TestFalse(TEXT("Authenticated account cannot run initial-13 simulator"),
		DominonlineQASafety::CanRunInitial13Simulation(true, true));
	TestFalse(TEXT("Initial-13 simulator is denied outside safe PIE"),
		DominonlineQASafety::CanRunInitial13Simulation(false, false));

	TestTrue(TEXT("Idle offline match can start from the local main menu"),
		DominonlineQASafety::CanStartOfflineMatch(true, false, true, true));
	TestFalse(TEXT("Authenticated profile blocks local match actions"),
		DominonlineQASafety::CanStartOfflineMatch(true, true, true, true));
	TestFalse(TEXT("An active match cannot be replaced"),
		DominonlineQASafety::CanStartOfflineMatch(true, false, false, false));
	TestFalse(TEXT("Match cannot start outside the main menu"),
		DominonlineQASafety::CanStartOfflineMatch(true, false, false, true));

	TestTrue(TEXT("Disconnected UDP transport may start an isolated local mock"),
		DominonlineQASafety::CanStartLocalMock(true, false, true));
	TestFalse(TEXT("Authenticated profile blocks local mock startup"),
		DominonlineQASafety::CanStartLocalMock(true, true, true));
	TestFalse(TEXT("Existing WebSocket/connected transport is never replaced"),
		DominonlineQASafety::CanStartLocalMock(true, false, false));
	TestTrue(TEXT("Only an active LocalMock accepts local network-fault controls"),
		DominonlineQASafety::CanControlLocalMock(true, true));
	TestFalse(TEXT("WebSocket or UDP never accepts local mock fault controls"),
		DominonlineQASafety::CanControlLocalMock(true, false));
	TestFalse(TEXT("Unsafe world cannot operate LocalMock"),
		DominonlineQASafety::CanControlLocalMock(false, true));
	return true;
}
#endif
