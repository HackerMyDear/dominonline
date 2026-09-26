#pragma once

#include "CoreMinimal.h"

// Shared, static presentation geometry. Centimetres from the floor, facing +X.
// No actors, tick, collision, animation or gameplay state in this description.
namespace DominoSeatedProxyV2
{
template<typename AddPart>
void Build(AddPart Add, const FVector& Shirt)
{
	const FVector Skin(0.48f, 0.25f, 0.13f);
	const FVector Trousers(0.035f, 0.045f, 0.06f);
	Add(TEXT("Torso"), FVector(27, 42, 49), FVector(0, 0, 80), Shirt);
	Add(TEXT("Neck"), FVector(12, 13, 13), FVector(1, 0, 107), Skin);
	Add(TEXT("Head"), FVector(21, 20, 25), FVector(2, 0, 120), Skin);
	Add(TEXT("Hair"), FVector(21.5f, 21, 11), FVector(0, 0, 130), FVector(0.035f, 0.022f, 0.014f));
	Add(TEXT("Nose"), FVector(6, 5, 7), FVector(12, 0, 120), Skin);
	Add(TEXT("Hips"), FVector(29, 36, 17), FVector(4, 0, 51), Trousers);
	for (int32 Side : {-1, 1})
	{
		const FString Prefix = Side < 0 ? TEXT("Left") : TEXT("Right");
		Add(*(Prefix + TEXT("Sleeve")), FVector(17, 15, 31), FVector(4, Side * 23, 88), Shirt);
		Add(*(Prefix + TEXT("Forearm")), FVector(29, 10, 11), FVector(20, Side * 22, 78), Shirt);
		Add(*(Prefix + TEXT("Hand")), FVector(12, 9, 6), FVector(37, Side * 20, 79), Skin);
		Add(*(Prefix + TEXT("Thigh")), FVector(40, 16, 17), FVector(19, Side * 11, 48), Trousers);
		Add(*(Prefix + TEXT("Shin")), FVector(13, 13, 38), FVector(34, Side * 11, 26), Trousers);
		Add(*(Prefix + TEXT("Shoe")), FVector(24, 14, 10), FVector(40, Side * 11, 6), FVector(0.024f, 0.018f, 0.013f));
	}
}
}
