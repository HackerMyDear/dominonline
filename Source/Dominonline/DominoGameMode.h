// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DominoGameMode.generated.h"

/**
 * ADominoGameMode
 *
 * Minimal base GameMode for Dominonline.
 * Domino rules, networking, and turn management will be added in later steps.
 */
UCLASS()
class DOMINONLINE_API ADominoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADominoGameMode();
};
