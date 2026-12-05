#pragma once
#include "CoreMinimal.h"
#include "DominonlineInventoryTypes.generated.h"

UENUM(BlueprintType)
enum class EDominonlineInventoryState : uint8 { Idle, Loading, Ready, Purchasing, Equipping, Error };

USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineNameStyle
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FLinearColor TextColor=FLinearColor::FromSRGBColor(FColor(240,230,202));
 UPROPERTY(BlueprintReadOnly) FLinearColor OutlineColor=FLinearColor::FromSRGBColor(FColor(36,26,18));
 UPROPERTY(BlueprintReadOnly) int32 OutlineStrength=0;
 UPROPERTY(BlueprintReadOnly) FString BadgeKey;
 UPROPERTY(BlueprintReadOnly) FString FrameKey;
 UPROPERTY(BlueprintReadOnly) float GlowStrength=0;
 UPROPERTY(BlueprintReadOnly) bool bAnimated=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineCosmeticItem
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString ItemId;
 UPROPERTY(BlueprintReadOnly) FString ItemKey;
 UPROPERTY(BlueprintReadOnly) FString DisplayName;
 UPROPERTY(BlueprintReadOnly) FString Description;
 UPROPERTY(BlueprintReadOnly) FString Category;
 UPROPERTY(BlueprintReadOnly) FString Rarity;
 UPROPERTY(BlueprintReadOnly) int32 RequiredLevel=1;
 UPROPERTY(BlueprintReadOnly) int64 CoinPrice=0;
 UPROPERTY(BlueprintReadOnly) bool bHasCoinPrice=false;
 UPROPERTY(BlueprintReadOnly) bool bCoinPurchasable=false;
 UPROPERTY(BlueprintReadOnly) bool bGiftable=false;
 UPROPERTY(BlueprintReadOnly) bool bTournamentExclusive=false;
 UPROPERTY(BlueprintReadOnly) bool bTournamentCoinPurchase=false;
 UPROPERTY(BlueprintReadOnly) bool bAdminGrantOnly=false;
 UPROPERTY(BlueprintReadOnly) bool bRealMoney=false;
 UPROPERTY(BlueprintReadOnly) FString RealMoneySku;
 UPROPERTY(BlueprintReadOnly) bool bStackable=false;
 UPROPERTY(BlueprintReadOnly) int32 MaxOwned=1;
 UPROPERTY(BlueprintReadOnly) bool bOwned=false;
 UPROPERTY(BlueprintReadOnly) bool bEquipped=false;
 UPROPERTY(BlueprintReadOnly) bool bLockedByLevel=false;
 UPROPERTY(BlueprintReadOnly) FString Metadata;
 UPROPERTY(BlueprintReadOnly) FDominonlineNameStyle NameStyle;
 // Seasons (20261202300000_novruz_season.sql): metadata.season marks seasonal items; the pass sells only in its window.
 UPROPERTY(BlueprintReadOnly) FString SeasonKey;
 UPROPERTY(BlueprintReadOnly) bool bSeasonPass=false;
 UPROPERTY(BlueprintReadOnly) bool bSeasonSaleOpen=true;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineOwnedCosmetic
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString InventoryId;
 UPROPERTY(BlueprintReadOnly) FString ItemId;
 UPROPERTY(BlueprintReadOnly) int32 Quantity=0;
 UPROPERTY(BlueprintReadOnly) FString AcquisitionSource;
 UPROPERTY(BlueprintReadOnly) FString AcquisitionReference;
 UPROPERTY(BlueprintReadOnly) FString AcquiredAt;
 UPROPERTY(BlueprintReadOnly) FString ExpiresAt;
 UPROPERTY(BlueprintReadOnly) bool bExpired=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineEquippedCosmetics
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString Category;
 UPROPERTY(BlueprintReadOnly) FString ItemId;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlinePurchaseResult
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString RequestId;
 UPROPERTY(BlueprintReadOnly) FString ItemId;
 UPROPERTY(BlueprintReadOnly) FString ItemKey;
 UPROPERTY(BlueprintReadOnly) FString InventoryId;
 UPROPERTY(BlueprintReadOnly) int64 AmountPaid=0;
 UPROPERTY(BlueprintReadOnly) int64 CoinBalance=0;
 UPROPERTY(BlueprintReadOnly) int32 Quantity=0;
 UPROPERTY(BlueprintReadOnly) bool bDuplicate=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineInventorySnapshot
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString UserId;
 UPROPERTY(BlueprintReadOnly) TArray<FString> Categories;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineCosmeticItem> Catalog;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineOwnedCosmetic> Owned;
 UPROPERTY(BlueprintReadOnly) TArray<FDominonlineEquippedCosmetics> Equipped;
};
namespace DominonlineInventoryProtocol
{
 DOMINONLINE_API bool ValidKey(const FString& Value,int32 Max=64);
 DOMINONLINE_API FDominonlineNameStyle ParseNameStyle(const FString& Metadata);
 /** Reads metadata.season / season_pass / sale_from / sale_to; the sale window is judged against ServerTime. */
 DOMINONLINE_API void ParseSeason(const FString& Metadata,const FDateTime& ServerTime,FDominonlineCosmeticItem& Item);
 DOMINONLINE_API bool ParseSnapshot(const FString& Json,const FString& OwnUser,FDominonlineInventorySnapshot& Out);
 DOMINONLINE_API bool ParsePurchase(const FString& Json,const FString& OwnUser,const FString& Key,const FString& Request,FDominonlinePurchaseResult& Out);
 DOMINONLINE_API FString Body(const FString& Key,const FString& Category=FString(),const FString& Request=FString());
 DOMINONLINE_API FString SafeError(int32 Status,const FString& Json);
}
