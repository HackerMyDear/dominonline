#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.generated.h"

class UBorder;
class UButton;
class UHorizontalBox;
class UTextBlock;
class UTexture2D;
class UWidgetTree;
class SDominoPlayerBadge;

// Shared building blocks for the 2026-11-23 UI redesign. Every screen builds its
// headers, cards, buttons, chips and player identities from these helpers so the
// game reads as one system. Presentation only: nothing here touches game state.
namespace DominoUi
{
enum class ECardVariant : uint8 { Normal, Selected, Hero };
enum class EButtonKind : uint8 { Primary, Secondary, Ghost, Danger };
enum class EChipTone : uint8 { Neutral, Gold, TeamA, TeamB, Danger, Felt };

struct FCard
{
    UWidget* Root = nullptr;   // add this to the parent
    UBorder* Body = nullptr;   // put content here
};

/** A raised card: soft drop shadow, opaque surface, 1 px light rim on top. */
DOMINONLINE_API FCard MakeCard(UWidgetTree& Tree, ECardVariant Variant = ECardVariant::Normal, FName Name = NAME_None);

/** Styles an existing button as one of the four kinds. */
DOMINONLINE_API void StyleButton(UButton* Button, EButtonKind Kind);

/** A labelled button. Caption text is centred, wraps, and uses the button type size. */
DOMINONLINE_API UButton* MakeButton(UWidgetTree& Tree, EButtonKind Kind, const FText& Caption, bool bPortrait = false,
    FName Name = NAME_None, UTextBlock** OutCaption = nullptr);

/** A round icon button; AccessibleName becomes its tooltip. */
DOMINONLINE_API UButton* MakeIconButton(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, float Diameter,
    const FText& AccessibleName, FName Name = NAME_None);

/** A pill-shaped status label. */
DOMINONLINE_API UBorder* MakeChip(UWidgetTree& Tree, const FText& Label, EChipTone Tone, int32 FontSize = 13,
    FName Name = NAME_None, UTextBlock** OutText = nullptr);
DOMINONLINE_API void SetChipTone(UBorder* Chip, UTextBlock* Text, EChipTone Tone);

/** Back arrow on the left, H1 title in the centre, optional widget on the right. */
DOMINONLINE_API UWidget* MakeScreenHeader(UWidgetTree& Tree, const FText& Title, bool bShowBack, bool bPortrait,
    UWidget* Right = nullptr, UButton** OutBack = nullptr, UTextBlock** OutTitle = nullptr);

/** A row of equal segments; SetSegmentedSelection highlights one. */
DOMINONLINE_API UHorizontalBox* MakeSegmentedTabs(UWidgetTree& Tree, const TArray<FText>& Labels, bool bPortrait,
    TArray<UButton*>* OutButtons = nullptr);
DOMINONLINE_API void SetSegmentedSelection(const TArray<UButton*>& Buttons, int32 Selected);

/** Full-screen dimming layer for modals. */
DOMINONLINE_API UBorder* MakeModalScrim(UWidgetTree& Tree, FName Name = NAME_None, float Opacity = .72f);

/** Applies the role-based type scale to a text block. */
DOMINONLINE_API void Type(UTextBlock* Text, DominoPresentationStyle::ETypeRole Role, bool bPortrait,
    const FLinearColor& Color, bool bHeading = false);
}

UENUM()
enum class EDominoBadgeTeam : uint8 { None, TeamA, TeamB };

/**
 * A player's identity at the table and in the room: round avatar, team ring,
 * name and a detail line. While it is the player's turn, a countdown arc runs
 * around the avatar and turns red when time is short.
 */
UCLASS()
class DOMINONLINE_API UDominoPlayerBadge : public UWidget
{
    GENERATED_BODY()
public:
    void Configure(int32 InPortraitSeat, float InAvatarSize = 56.f, bool bInVertical = false);
    void SetIdentity(const FText& InName, const FText& InDetail);
    void SetTeam(EDominoBadgeTeam InTeam);
    /** Progress 1 = full time left, 0 = expired. Negative hides the arc. */
    void SetTurnProgress(float InProgress, bool bInUrgent);
    void SetReady(bool bInReady);
    void SetEmpty(bool bInEmpty);
    void SetHighlighted(bool bInHighlighted);

    float GetTurnProgressForTest() const { return TurnProgress; }
    bool IsUrgentForTest() const { return bUrgent; }
    bool IsReadyForTest() const { return bReady; }
    bool IsEmptyForTest() const { return bEmpty; }
    FText GetNameForTest() const { return Name; }

    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void SynchronizeProperties() override;
private:
    UPROPERTY() TObjectPtr<UTexture2D> Portrait;
    FText Name;
    FText Detail;
    EDominoBadgeTeam Team = EDominoBadgeTeam::None;
    int32 PortraitSeat = 0;
    float AvatarSize = 56.f;
    float TurnProgress = -1.f;
    bool bUrgent = false;
    bool bReady = false;
    bool bEmpty = false;
    bool bHighlighted = false;
    bool bVertical = false;
    TSharedPtr<SDominoPlayerBadge> Slate;
};
