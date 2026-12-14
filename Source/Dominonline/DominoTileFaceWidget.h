#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "DominoTileFaceWidget.generated.h"

/** Vector domino face: sharp at any UI scale, without a texture per tile. */
UCLASS()
class DOMINONLINE_API UDominoTileFaceWidget : public UWidget
{
    GENERATED_BODY()
public:
    void Configure(int32 InTop, int32 InBottom, bool bInSelected);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    int32 Top = 0;
    int32 Bottom = 0;
    bool bSelected = false;
};

UENUM()
enum class EDominoPresentationGlyph : uint8
{
    Computer, People, Lock, Book, Settings, Exit, Sound,
    LeftArrow, RightArrow, Center, Elder, Mature, Young, Ornament, Trophy,
    Home, Domino, Bag, Tea, Globe,
    Menu, Back, Plus, Check, Copy, Close, Chevron,
    Gift, Bowl, Hookah, Tag, Clipboard
};

/** Small vector symbols use the same stroke weight and stay sharp on mobile. */
UCLASS()
class DOMINONLINE_API UDominoPresentationGlyphWidget : public UWidget
{
    GENERATED_BODY()
public:
    void Configure(EDominoPresentationGlyph InGlyph, float InSize = 40.f, FLinearColor InTint = FLinearColor::White);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    EDominoPresentationGlyph Glyph = EDominoPresentationGlyph::Computer;
    float Size = 40.f;
    FLinearColor Tint = FLinearColor::White;
};
