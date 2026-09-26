// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoCafeEnvironment.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class USceneComponent;

/** Lightweight presentation-only café room shared by both gameplay cameras. */
UCLASS()
class DOMINONLINE_API ADominoCafeEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ADominoCafeEnvironment();

	int32 GetEnvironmentMeshCount() const { return EnvironmentMeshes.Num(); }
	int32 GetImportantDynamicLightCount() const { return CafeLights.Num(); }
	int32 GetCuratedPropCount() const { return CuratedProps.Num(); }
	bool HasCoreCafeSpace() const;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Cafe")
	TObjectPtr<USceneComponent> PresentationRoot;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Cafe")
	TArray<TObjectPtr<UStaticMeshComponent>> EnvironmentMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Cafe")
	TArray<TObjectPtr<UStaticMeshComponent>> CuratedProps;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Cafe")
	TArray<TObjectPtr<UPointLightComponent>> CafeLights;

private:
	TObjectPtr<UStaticMeshComponent> CreateBox(
		const TCHAR* Name,
		const FVector& Dimensions,
		const FVector& Location,
		const FVector& Color,
		bool bIsProp = false,
		const FRotator& Rotation = FRotator::ZeroRotator);
	TObjectPtr<UStaticMeshComponent> CreateCylinder(
		const TCHAR* Name,
		float Radius,
		float Height,
		const FVector& Location,
		const FVector& Color,
		bool bIsProp = false,
		const FRotator& Rotation = FRotator::ZeroRotator);
	void CreateLantern(const TCHAR* Name, const FVector& Location);
	void CreateTeaService(const TCHAR* Name, const FVector& Location);
};
