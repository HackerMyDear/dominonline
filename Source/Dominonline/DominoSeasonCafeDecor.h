#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoSeasonCafeDecor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;

/**
 * Seasonal cafe decorations for the V2 cafe (Yeni il 2027 first). Presentation only.
 * Keys come from DominoSeason::ActiveCafeDecor(UDominoSeasonSubsystem::GetStatus()):
 *   snowfall      night sky with falling snow on both side windows
 *   frost_windows frost creeping in from the window frames
 *   yolka         lit fir tree with gifts against the rear wall, left of the centre carpet
 *   garland       twinkling bulb swags along the rear and side cornices
 *   snow_globe    snow globe: on the menu table, on the tea cabinet during a match
 * Nothing is loaded until a key turns on; nothing enters the table keep-out box.
 * Assets: /Game/Art/V2/Seasonal/NewYear (ArtSource/Blender/Scripts/import_new_year_props.py).
 */
namespace DominoSeasonCafeDecor
{
	DOMINONLINE_API const TArray<FString>& KnownKeys();
	/** Hero-table volume (actor space) that decorations must never touch while a match runs. */
	DOMINONLINE_API FBox TableKeepOut();
	/** Garland bulb positions (actor space): rear cornice swags then both side cornices. */
	DOMINONLINE_API TArray<FVector> GarlandBulbPoints();
	/** Snow-globe transform (actor space) for the main menu or for a match. */
	DOMINONLINE_API FTransform SnowGlobeTransform(bool bMainMenu);
}

UCLASS()
class DOMINONLINE_API ADominoSeasonCafeDecor : public AActor
{
	GENERATED_BODY()
public:
	ADominoSeasonCafeDecor();

	/** Shows exactly these keys (unknown keys are ignored). */
	void ApplyKeys(const TArray<FString>& Keys);
	/** Re-reads the season subsystem. Called on BeginPlay and on every OnSeasonChanged. */
	void RefreshFromSeason();
	/** Moves the snow globe between the menu table and the tea cabinet. */
	void SetMainMenu(bool bMainMenu);

	const TArray<FString>& GetShownKeys() const { return Shown; }
	bool IsShowing(const FString& Key) const { return Shown.Contains(Key); }
	/** Visible decoration primitives (for tests and the keep-out check). */
	void GetVisibleDecor(TArray<UPrimitiveComponent*>& Out) const;
	int32 GetGarlandBulbCount() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Yolka;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Gifts;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SnowGlobe;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> WindowSnow;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> WindowFrost;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UInstancedStaticMeshComponent>> GarlandBulbs;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GarlandWire;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> TreeLights;

	TArray<FString> Shown;
	bool bMainMenu = true;
	bool bGarlandBuilt = false;
	FDelegateHandle SeasonHandle;
	FTimerHandle MenuPoll;

	void PollMainMenu();
	void ShowMesh(UStaticMeshComponent* Mesh, bool bShow, const TCHAR* MeshPath, const TCHAR* MaterialPath = nullptr);
	void BuildGarland();
};
