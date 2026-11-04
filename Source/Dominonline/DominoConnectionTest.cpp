// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoConnectionRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoConnectionTest,
	"Dominonline.DominoConnection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoConnectionTest::RunTest(const FString& Parameters)
{
	// All four seats start connected and owned by their real players.
	{
		FDominoConnectionRules State;
		for (int32 PlayerIndex = 0; PlayerIndex < FDominoConnectionRules::PlayerCount; ++PlayerIndex)
		{
			TestFalse(TEXT("Initial: player is connected"), State.IsDisconnected(PlayerIndex));
			TestFalse(TEXT("Initial: player is not bot-controlled"), State.IsBotControlled(PlayerIndex));
		}
	}

	// Every valid seat can disconnect and becomes bot-controlled immediately.
	{
		FDominoConnectionRules State;
		for (int32 PlayerIndex = 0; PlayerIndex < FDominoConnectionRules::PlayerCount; ++PlayerIndex)
		{
			const FDominoConnectionResult Result = State.DisconnectPlayer(PlayerIndex);
			TestTrue(TEXT("Disconnect: valid player succeeds"), Result.IsSuccess());
			TestTrue(TEXT("Disconnect: first call changes state"), Result.bStateChanged);
			TestTrue(TEXT("Disconnect: player is disconnected"), State.IsDisconnected(PlayerIndex));
			TestTrue(TEXT("Disconnect: player is bot-controlled"), State.IsBotControlled(PlayerIndex));
		}
	}

	// Reconnection restores the real player immediately, regardless of turn ownership.
	{
		FDominoConnectionRules State;
		State.DisconnectPlayer(0);
		TestFalse(TEXT("Disconnected off-turn seat: bot does not act yet"), State.ShouldBotAct(0, 1));

		const FDominoConnectionResult OffTurnReconnect = State.ReconnectPlayer(0);
		TestTrue(TEXT("Off-turn reconnect succeeds"), OffTurnReconnect.IsSuccess());
		TestTrue(TEXT("Off-turn reconnect changes state"), OffTurnReconnect.bStateChanged);
		TestFalse(TEXT("Off-turn reconnect clears disconnected state"), State.IsDisconnected(0));
		TestFalse(TEXT("Off-turn reconnect clears bot control"), State.IsBotControlled(0));
		TestFalse(TEXT("Off-turn reconnect leaves bot ineligible"), State.ShouldBotAct(0, 1));

		State.DisconnectPlayer(0);
		TestTrue(TEXT("Disconnected on-turn seat: bot is eligible"), State.ShouldBotAct(0, 0));
		State.ReconnectPlayer(0);
		TestFalse(TEXT("On-turn reconnect: bot immediately becomes ineligible"), State.ShouldBotAct(0, 0));
	}

	// Bot eligibility requires both disconnection and current-turn ownership.
	{
		FDominoConnectionRules State;
		State.DisconnectPlayer(2);
		TestTrue(TEXT("Eligibility: disconnected current player may act"), State.ShouldBotAct(2, 2));
		TestFalse(TEXT("Eligibility: disconnected non-current player may not act"), State.ShouldBotAct(2, 1));
		TestFalse(TEXT("Eligibility: connected current player may not act as bot"), State.ShouldBotAct(1, 1));
		TestFalse(TEXT("Eligibility: invalid seat may not act"), State.ShouldBotAct(-1, 2));
		TestFalse(TEXT("Eligibility: invalid current turn may not act"), State.ShouldBotAct(2, 4));
	}

	// Repeated operations are successful, deterministic, and idempotent.
	{
		FDominoConnectionRules State;
		const FDominoConnectionResult FirstDisconnect = State.DisconnectPlayer(3);
		const FDominoConnectionResult SecondDisconnect = State.DisconnectPlayer(3);
		TestTrue(TEXT("Repeated disconnect: first succeeds"), FirstDisconnect.IsSuccess());
		TestTrue(TEXT("Repeated disconnect: second succeeds"), SecondDisconnect.IsSuccess());
		TestTrue(TEXT("Repeated disconnect: first changes state"), FirstDisconnect.bStateChanged);
		TestFalse(TEXT("Repeated disconnect: second is a no-op"), SecondDisconnect.bStateChanged);
		TestTrue(TEXT("Repeated disconnect: seat remains disconnected"), State.IsDisconnected(3));

		const FDominoConnectionResult FirstReconnect = State.ReconnectPlayer(3);
		const FDominoConnectionResult SecondReconnect = State.ReconnectPlayer(3);
		TestTrue(TEXT("Repeated reconnect: first succeeds"), FirstReconnect.IsSuccess());
		TestTrue(TEXT("Repeated reconnect: second succeeds"), SecondReconnect.IsSuccess());
		TestTrue(TEXT("Repeated reconnect: first changes state"), FirstReconnect.bStateChanged);
		TestFalse(TEXT("Repeated reconnect: second is a no-op"), SecondReconnect.bStateChanged);
		TestFalse(TEXT("Repeated reconnect: seat remains connected"), State.IsDisconnected(3));
	}

	// Invalid indices are rejected without changing any seat.
	{
		FDominoConnectionRules State;
		State.DisconnectPlayer(1);
		const FDominoConnectionResult Negative = State.DisconnectPlayer(-1);
		const FDominoConnectionResult TooHigh = State.ReconnectPlayer(4);
		TestFalse(TEXT("Invalid disconnect is rejected"), Negative.IsSuccess());
		TestEqual(TEXT("Invalid disconnect reports player index"),
			Negative.Failure, EDominoConnectionFailure::InvalidPlayerIndex);
		TestFalse(TEXT("Invalid reconnect is rejected"), TooHigh.IsSuccess());
		TestEqual(TEXT("Invalid reconnect reports player index"),
			TooHigh.Failure, EDominoConnectionFailure::InvalidPlayerIndex);
		TestFalse(TEXT("Invalid operation: player 0 remains connected"), State.IsDisconnected(0));
		TestTrue(TEXT("Invalid operation: player 1 remains disconnected"), State.IsDisconnected(1));
		TestFalse(TEXT("Invalid operation: player 2 remains connected"), State.IsDisconnected(2));
		TestFalse(TEXT("Invalid operation: player 3 remains connected"), State.IsDisconnected(3));
	}

	return true;
}
#endif
