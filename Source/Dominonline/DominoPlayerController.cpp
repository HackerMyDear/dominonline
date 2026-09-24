// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPlayerController.h"

#include "DominoGameMode.h"

void ADominoPlayerController::ServerRequestPlayTile_Implementation(
	int32 HandTileIndex,
	int32 BoardSide)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		DominoMode->TryPlayTileForController(this, HandTileIndex, BoardSide);
	}
}

void ADominoPlayerController::ServerRequestPass_Implementation()
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		DominoMode->TryPassForController(this);
	}
}

void ADominoPlayerController::ServerSubmitExtensionVote_Implementation(int32 Vote)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		DominoMode->SubmitExtensionVoteForController(
			this,
			static_cast<EDominoExtensionVote>(Vote));
	}
}
