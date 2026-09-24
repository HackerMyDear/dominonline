// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DominoPlayerController.generated.h"

/** Client-owned command surface. The GameMode derives the authoritative seat. */
UCLASS()
class DOMINONLINE_API ADominoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(Server, Reliable)
	void ServerRequestPlayTile(int32 HandTileIndex, int32 BoardSide);

	UFUNCTION(Server, Reliable)
	void ServerRequestPass();

	UFUNCTION(Server, Reliable)
	void ServerSubmitExtensionVote(int32 Vote);
};
