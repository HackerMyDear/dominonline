#pragma once

#include "CoreMinimal.h"
#include "DominoMobilePresentation.generated.h"

/** Owner-only preference. It never changes a match or replicates to the server. */
UENUM(BlueprintType)
enum class EDominoGameplayOrientation : uint8
{
    Portrait,
    Landscape
};

/** Local-only camera preferences. These values are never replicated or sent to a match server. */
struct FDominoCameraControlPreference
{
    /** Off until the player turns it on in the game menu. */
    bool bGyroscopeEnabled = false;
    float GyroscopeSensitivity = 0.55f;
    float TouchSensitivity = 0.85f;
};

/** Only qualified empty-table taps enter this recognizer. Other touches cancel it. */
struct FDominoTableDoubleTap
{
    double LastTime = -1;
    FVector2D LastPosition = FVector2D::ZeroVector;
    int32 LastSeat = INDEX_NONE;
    float LastDeadline = -1;
    void Cancel() { LastTime = -1; }
    bool Tap(FVector2D Position, double Time, int32 Seat, float Deadline)
    {
        if (Seat<0 || Seat>3 || !FMath::IsFinite(Time) || !FMath::IsFinite(Deadline) || Position.ContainsNaN()) {Cancel();return false;}
        const bool bDouble=LastTime>=0 && Time-LastTime>=.07 && Time-LastTime<=.32
            && FVector2D::Distance(Position,LastPosition)<=24.f && Seat==LastSeat && Deadline==LastDeadline;
        if(bDouble) Cancel();
        else {LastTime=Time;LastPosition=Position;LastSeat=Seat;LastDeadline=Deadline;}
        return bDouble;
    }
};

namespace DominoMobilePresentation
{
    inline bool IsPortrait(const FIntPoint& Viewport)
    {
        return Viewport.X > 0 && Viewport.Y > Viewport.X;
    }

    inline FVector2D DesignSize(const FIntPoint& Viewport)
    {
        return IsPortrait(Viewport)
            ? FVector2D(720.f, FMath::Max(1040.f, 720.f * Viewport.Y / Viewport.X))
            : FVector2D(1280.f, 720.f);
    }

    /** In-match HUD canvas. Landscape widens to the screen so panels reach its edges,
        and phone-wide screens use a taller canvas so the controls render smaller. */
    inline FVector2D HudDesignSize(const FIntPoint& Viewport)
    {
        if (Viewport.X <= 0 || Viewport.Y <= 0 || IsPortrait(Viewport)) return DesignSize(Viewport);
        const float Aspect = static_cast<float>(Viewport.X) / Viewport.Y;
        const float Height = Aspect >= 1.95f ? 800.f : 720.f;
        return FVector2D(FMath::Max(1280.f, Height * Aspect), Height);
    }

    DOMINONLINE_API EDominoGameplayOrientation LoadPreference(const FString& IniPath);
    DOMINONLINE_API void SavePreference(EDominoGameplayOrientation Orientation, const FString& IniPath);
    DOMINONLINE_API FDominoCameraControlPreference LoadCameraControlPreference(const FString& IniPath);
    DOMINONLINE_API void SaveCameraControlPreference(const FDominoCameraControlPreference& Preference, const FString& IniPath);

    /** Screen-relative horizontal tilt after Unreal has reoriented Android motion data. */
    DOMINONLINE_API float HorizontalTiltRadians(const FVector& Tilt, bool bPortrait, bool bLandscapeRight);
    DOMINONLINE_API float ApplyAngularDeadZone(float AngleRadians, float DeadZoneRadians);
}
