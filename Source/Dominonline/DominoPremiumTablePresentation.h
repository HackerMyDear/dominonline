#pragma once

#include "CoreMinimal.h"
#include "DominoTablePresentation.h"

// Presentation only. Board coordinates, logical seat indices and input planes
// remain owned by the existing gameplay systems.
namespace DominoPremiumTablePresentation
{
inline constexpr const TCHAR* TableAsset = TEXT("/Game/Art/V2/Furniture/SM_V2_DominoTable_Hero.SM_V2_DominoTable_Hero");
inline constexpr const TCHAR* ChairAsset = TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair");
inline constexpr const TCHAR* WalnutAsset = TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Walnut.M_PM31_Walnut");
inline constexpr const TCHAR* FeltAsset = TEXT("/Game/Art/V2/Materials/Instances/MI_V2_TableFelt.MI_V2_TableFelt");
inline constexpr float FeltSurfaceZ = 74.9f;
inline constexpr float ChairSetback = 24.f;
// Adaptive exposure and balanced mobile multi-point lighting shared across menu and gameplay cameras.
// The darker felt shifts histogram metering. Reserve highlight headroom for
// faces on desktop as well as ES3.1 instead of bleaching skin and green cloth.
inline constexpr float DesktopExposureBias = -0.30f;
inline constexpr float MobileExposureBias = -0.30f;
inline constexpr float ExposureBias = MobileExposureBias;
inline constexpr float ExposureMinLuminance = 0.03f;
inline constexpr float ExposureMaxLuminance = 16.f;
inline constexpr float ExposureHistogramLowPercent = 55.f;
inline constexpr float ExposureHistogramHighPercent = 94.f;
inline constexpr float MobileTableFillLumens = 680.f;
inline constexpr float MobileTableFillHeight = 285.f;
inline constexpr float MobileTableFillOffsetX = -28.f;
inline constexpr float MobileSeatedFillLumens = 250.f;
inline constexpr float MobileSideWrapFillLumens = 210.f;
inline constexpr float MobileRearFillLumens = 240.f;
inline constexpr float MobileBgTableLumens = 175.f;
inline constexpr float MobileNicheLumens = 140.f;
inline constexpr float MobileSconceLumens = 105.f;
inline constexpr float ExposureBiasForQuality(int32 LightingQuality)
{
    return LightingQuality > 0 ? DesktopExposureBias : MobileExposureBias;
}

// Physical presentation slots: local, across, left, right. These are not
// replicated player indices. The imported chair faces +Y, with its back at -Y.
inline const TCHAR* ChairComponentName(int32 Slot)
{
    const TCHAR* Names[] = {TEXT("PremiumLoungeHeroLocal"), TEXT("PremiumLoungeHeroAcross"),
        TEXT("PremiumLoungeHeroLeft"), TEXT("PremiumLoungeHeroRight")};
    return Slot >= 0 && Slot < 4 ? Names[Slot] : TEXT("");
}
inline FTransform ChairTransform(int32 Slot)
{
    const float X = DominoTablePresentation::SeatX + ChairSetback;
    const float Y = DominoTablePresentation::SeatY + ChairSetback;
    const FVector Locations[] = {FVector(-X,0,0), FVector(X,0,0), FVector(0,-Y,0), FVector(0,Y,0)};
    const float Yaws[] = {-90.f,90.f,0.f,180.f};
    return Slot >= 0 && Slot < 4 ? FTransform(FRotator(0,Yaws[Slot],0), Locations[Slot]) : FTransform::Identity;
}
}
