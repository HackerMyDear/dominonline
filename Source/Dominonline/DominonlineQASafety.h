#pragma once

#if !UE_BUILD_SHIPPING

#include "CoreMinimal.h"
#include "Engine/World.h"

/** Pure fail-closed predicates shared by the developer dashboard and its tests. */
namespace DominonlineQASafety
{
	inline bool CanRunInitial13Simulation(bool bSafeContext, bool bHasAuthenticatedSession)
	{ return bSafeContext && !bHasAuthenticatedSession; }
	inline bool CanOpen(bool bIsPIE, ENetMode NetMode, bool bLocalController, bool bShippingBuild)
	{
		return !bShippingBuild && bIsPIE && NetMode == NM_Standalone && bLocalController;
	}

	inline bool CanStartOfflineMatch(bool bSafeContext, bool bHasAuthenticatedSession,
		bool bAtMainMenu, bool bMatchIdle)
	{
		return bSafeContext && !bHasAuthenticatedSession && bAtMainMenu && bMatchIdle;
	}

	inline bool CanStartLocalMock(bool bSafeContext, bool bHasAuthenticatedSession,
		bool bTransportIsUdpAndDisconnected)
	{
		return bSafeContext && !bHasAuthenticatedSession && bTransportIsUdpAndDisconnected;
	}

	inline bool CanControlLocalMock(bool bSafeContext, bool bTransportIsLocalMock)
	{
		return bSafeContext && bTransportIsLocalMock;
	}
}

#endif
