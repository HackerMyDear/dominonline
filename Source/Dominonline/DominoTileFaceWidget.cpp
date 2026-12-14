#include "DominoTileFaceWidget.h"
#include "DominoPresentationStyle.h"
#include "DominoTile.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
#include <initializer_list>

class SDominoTileFace final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoTileFace) : _Top(0), _Bottom(0), _Selected(false) {}
        SLATE_ATTRIBUTE(int32, Top)
        SLATE_ATTRIBUTE(int32, Bottom)
        SLATE_ATTRIBUTE(bool, Selected)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Top = Args._Top; Bottom = Args._Bottom; bSelected = Args._Selected;
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(52.f, 92.f); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
    {
        const FVector2D Size = Geometry.GetLocalSize();
        const FVector2D Unit = Size / FVector2D(52.f, 92.f);
        const FLinearColor Tint = Style.GetColorAndOpacityTint();
        const bool bFaceSelected=bSelected.Get();
        auto Box = [&](FVector2D Pos, FVector2D Extent, const FSlateBrush& Brush, int32 Offset)
        {
            FSlateDrawElement::MakeBox(Elements, Layer + Offset,
                Geometry.ToPaintGeometry(Extent * Unit, FSlateLayoutTransform(Pos * Unit)),
                &Brush, ESlateDrawEffect::None, Tint * Brush.GetTint(Style));
        };
        const FSlateRoundedBoxBrush Shadow(FLinearColor(0.f, 0.f, 0.f, 0.35f), 6.f);
        const FSlateRoundedBoxBrush TileEdge(FLinearColor(0.34f, 0.25f, 0.13f), 6.f);
        const FSlateRoundedBoxBrush Body(FLinearColor(0.91f, 0.86f, 0.74f), 6.f,
            bFaceSelected ? DominoPresentationStyle::Brass : FLinearColor(0.57f, 0.52f, 0.42f), bFaceSelected ? 3.f : 1.f);
        const FSlateRoundedBoxBrush Pip(FLinearColor(0.025f, 0.033f, 0.028f), 3.f);
        const FSlateRoundedBoxBrush Divider(FLinearColor(0.32f, 0.30f, 0.25f), 0.5f);
        const FSlateRoundedBoxBrush Bevel(FLinearColor(1.f, 0.98f, 0.91f, 0.48f), 2.f);
        if (bFaceSelected)
        {
            const FSlateRoundedBoxBrush Halo(DominoPresentationStyle::Brass.CopyWithNewOpacity(0.26f), 8.f);
            Box(FVector2D(0, 0), FVector2D(52, 90), Halo, 0);
            Box(FVector2D(3, 7), FVector2D(48, 85), Shadow, 1);
            Box(FVector2D(2, 4), FVector2D(49, 86), TileEdge, 2);
        }
        else
        {
            Box(FVector2D(1, 4), FVector2D(50, 88), Shadow, 1);
        }
        Box(FVector2D(1, 1), FVector2D(50, bFaceSelected ? 84.f : 87.f), Body, 3);
        Box(FVector2D(6, 4), FVector2D(40, 2), Bevel, 4);
        Box(FVector2D(8, 44), FVector2D(36, 1.8f), Divider, 4);
        for (int32 Half = 0; Half < 2; ++Half)
        {
            const int32 Count = FMath::Clamp(Half == 0 ? Top.Get() : Bottom.Get(), 0, 6);
            for (int32 Row = 0; Row < 3; ++Row)
                for (int32 Col = 0; Col < 3; ++Col)
                {
                    const bool bCorner = Row != 1 && Col != 1;
                    const bool bDiagonal = (Row == 0 && Col == 0) || (Row == 2 && Col == 2);
                    const bool bCenter = Row == 1 && Col == 1;
                    const bool bDot = (Count == 1 && bCenter) || (Count == 2 && bDiagonal)
                        || (Count == 3 && (bDiagonal || bCenter)) || (Count == 4 && bCorner)
                        || (Count == 5 && (bCorner || bCenter)) || (Count == 6 && Col != 1);
                    if (bDot) Box(FVector2D(11.4f + Col * 11, 10.4f + Row * 11 + Half * 43), FVector2D(7.2f, 7.2f), Pip, 5);
                }
        }
        return Layer + 5;
    }
private:
    TAttribute<int32> Top, Bottom;
    TAttribute<bool> bSelected;
};

void UDominoTileFaceWidget::Configure(int32 InTop, int32 InBottom, bool bInSelected)
{
    if (!FDominoTile::IsValidPip(InTop) || !FDominoTile::IsValidPip(InBottom)) return;
    Top = InTop; Bottom = InBottom; bSelected = bInSelected;
    if (auto Cached=GetCachedWidget()) Cached->Invalidate(EInvalidateWidgetReason::Paint);
}

TSharedRef<SWidget> UDominoTileFaceWidget::RebuildWidget()
{
    const TWeakObjectPtr<UDominoTileFaceWidget> WeakThis(this);
    return SNew(SDominoTileFace)
        .Top_Lambda([WeakThis](){return WeakThis.IsValid()?WeakThis->Top:0;})
        .Bottom_Lambda([WeakThis](){return WeakThis.IsValid()?WeakThis->Bottom:0;})
        .Selected_Lambda([WeakThis](){return WeakThis.IsValid() && WeakThis->bSelected;});
}

class SDominoPresentationGlyph final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoPresentationGlyph) : _Glyph(EDominoPresentationGlyph::Computer), _Size(40.f) {}
        SLATE_ARGUMENT(EDominoPresentationGlyph, Glyph)
        SLATE_ARGUMENT(float, Size)
        SLATE_ARGUMENT(FLinearColor, Tint)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Glyph = Args._Glyph; Size = Args._Size; Tint = Args._Tint; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
    {
        const FVector2D Unit = Geometry.GetLocalSize() / FVector2D(48.f, 48.f);
        const FLinearColor Color = (Tint == FLinearColor::White ? DominoPresentationStyle::Ivory : Tint) * Style.GetColorAndOpacityTint();
        auto Line = [&](std::initializer_list<FVector2D> Points, float Width = 2.2f)
        {
            TArray<FVector2D> Vertices;
            for (const FVector2D Point : Points) Vertices.Add(Point * Unit);
            FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), Vertices,
                ESlateDrawEffect::None, Color, true, Width * Unit.X);
        };
        auto Shape = [&](FVector2D Position, FVector2D Extent, float Radius, bool bFill)
        {
            const FSlateRoundedBoxBrush Brush(bFill ? Color : FLinearColor::Transparent,
                Radius * Unit.X, bFill ? FLinearColor::Transparent : Color, bFill ? 0.f : 2.2f * Unit.X);
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Extent * Unit,
                FSlateLayoutTransform(Position * Unit)), &Brush, ESlateDrawEffect::None, Brush.GetTint(Style));
        };
        auto Person = [&](float X, float Y, float Scale = 1.f)
        {
            Shape(FVector2D(X + 5 * Scale, Y), FVector2D(10 * Scale, 10 * Scale), 5 * Scale, true);
            Shape(FVector2D(X, Y + 12 * Scale), FVector2D(20 * Scale, 15 * Scale), 6 * Scale, false);
        };
        switch (Glyph)
        {
        case EDominoPresentationGlyph::Computer:
            Shape(FVector2D(4, 8), FVector2D(28, 22), 3, false);
            Line({ {18, 30}, {18, 37} }); Line({ {9, 38}, {27, 38} });
            Shape(FVector2D(34, 20), FVector2D(10, 19), 2, false);
            Shape(FVector2D(37, 23), FVector2D(3, 3), 1.5f, true);
            Shape(FVector2D(37, 32), FVector2D(3, 3), 1.5f, true);
            break;
        case EDominoPresentationGlyph::People:
            Person(4, 15, 0.8f); Person(27, 15, 0.8f); Person(15, 7, 0.9f); break;
        case EDominoPresentationGlyph::Lock:
            Shape(FVector2D(10, 21), FVector2D(28, 20), 4, false);
            Shape(FVector2D(16, 7), FVector2D(16, 23), 8, false);
            Shape(FVector2D(22, 27), FVector2D(4, 7), 2, true); break;
        case EDominoPresentationGlyph::Book:
            Line({ {24, 12}, {10, 8}, {5, 9}, {5, 36}, {10, 35}, {24, 39}, {24, 12}, {38, 8}, {43, 9}, {43, 36}, {38, 35}, {24, 39} });
            Line({ {10, 16}, {18, 18} }, 1.4f); Line({ {10, 23}, {18, 25} }, 1.4f); break;
        case EDominoPresentationGlyph::Settings:
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const float X = 12.f + Index * 12.f;
                Line({ {X, 7}, {X, 41} });
                Shape(FVector2D(X - 4, Index == 1 ? 14.f : 27.f), FVector2D(8, 8), 4, true);
            }
            break;
        case EDominoPresentationGlyph::Exit:
            Line({ {26, 7}, {40, 7}, {40, 41}, {26, 41} });
            Line({ {5, 24}, {30, 24} }); Line({ {22, 16}, {30, 24}, {22, 32} }); break;
        case EDominoPresentationGlyph::Sound:
            Line({ {8, 18}, {16, 18}, {25, 10}, {25, 38}, {16, 30}, {8, 30}, {8, 18} });
            Line({ {31, 17}, {35, 24}, {31, 31} }); Line({ {37, 11}, {43, 24}, {37, 37} }); break;
        case EDominoPresentationGlyph::LeftArrow:
            Line({ {39, 24}, {8, 24} }); Line({ {19, 13}, {8, 24}, {19, 35} }); break;
        case EDominoPresentationGlyph::RightArrow:
            Line({ {9, 24}, {40, 24} }); Line({ {29, 13}, {40, 24}, {29, 35} }); break;
        case EDominoPresentationGlyph::Center:
            Shape(FVector2D(11, 11), FVector2D(26, 26), 13, false);
            Shape(FVector2D(20, 20), FVector2D(8, 8), 4, true); break;
        case EDominoPresentationGlyph::Elder:
        case EDominoPresentationGlyph::Mature:
        case EDominoPresentationGlyph::Young:
            Shape(FVector2D(6, 6), FVector2D(36, 36), 18, false);
            Shape(FVector2D(17, 13), FVector2D(14, 18), 7, false);
            Line({ {11, 37}, {16, 31}, {32, 31}, {37, 37} });
            if (Glyph == EDominoPresentationGlyph::Elder)
            {
                Shape(FVector2D(15, 11), FVector2D(20, 6), 3, true);
                Line({ {19, 27}, {24, 32}, {29, 27} });
            }
            else if (Glyph == EDominoPresentationGlyph::Mature)
            {
                Line({ {20, 26}, {24, 24}, {28, 26} });
                Line({ {18, 32}, {24, 39}, {30, 32} });
            }
            else Line({ {17, 17}, {23, 11}, {31, 15} }, 3.f);
            break;
        case EDominoPresentationGlyph::Ornament:
            Line({ {3, 24}, {15, 24}, {24, 15}, {33, 24}, {24, 33}, {15, 24} }, 1.2f);
            Line({ {33, 24}, {45, 24} }, 1.2f); break;
        case EDominoPresentationGlyph::Trophy:
            Line({ {13,8}, {35,8}, {33,23}, {29,29}, {24,31}, {19,29}, {15,23}, {13,8} });
            Line({ {13,12}, {6,12}, {7,22}, {16,26} });
            Line({ {35,12}, {42,12}, {41,22}, {32,26} });
            Line({ {24,31}, {24,38}, {16,38}, {13,42}, {35,42}, {32,38}, {24,38} }); break;
        case EDominoPresentationGlyph::Home:
            Line({{4,23},{24,5},{44,23},{38,23},{38,42},{28,42},{28,29},{19,29},{19,42},{10,42},{10,23}}); break;
        case EDominoPresentationGlyph::Domino:
            Shape({10,3},{28,42},4,false); Line({{13,24},{35,24}});
            Shape({17,10},{5,5},2.5f,true); Shape({26,15},{5,5},2.5f,true);
            Shape({17,29},{5,5},2.5f,true); Shape({26,36},{5,5},2.5f,true); break;
        case EDominoPresentationGlyph::Bag:
            Shape({9,13},{30,30},4,false); Line({{17,16},{17,7},{31,7},{31,16}}); Line({{17,27},{31,27}}); break;
        case EDominoPresentationGlyph::Tea:
            Line({{10,17},{32,17},{30,36},{12,36},{10,17}}); Line({{32,19},{41,19},{40,29},{32,29}});
            Line({{7,42},{37,42}}); Line({{17,10},{15,5},{17,1}}); Line({{26,10},{24,5},{26,1}}); break;
        case EDominoPresentationGlyph::Globe:
            Shape({4,4},{40,40},20,false); Shape({15,4},{18,40},9,false);
            Line({{5,24},{43,24}}); Line({{9,13},{39,13}}); Line({{9,35},{39,35}}); break;
        case EDominoPresentationGlyph::Menu:
            Line({{8,13},{40,13}}, 3.f); Line({{8,24},{40,24}}, 3.f); Line({{8,35},{40,35}}, 3.f); break;
        case EDominoPresentationGlyph::Back:
            Line({{29,9},{14,24},{29,39}}, 3.2f); break;
        case EDominoPresentationGlyph::Chevron:
            Line({{19,9},{34,24},{19,39}}, 3.2f); break;
        case EDominoPresentationGlyph::Plus:
            Line({{24,8},{24,40}}, 3.2f); Line({{8,24},{40,24}}, 3.2f); break;
        case EDominoPresentationGlyph::Check:
            Line({{8,25},{19,36},{41,12}}, 3.4f); break;
        case EDominoPresentationGlyph::Close:
            Line({{11,11},{37,37}}, 3.2f); Line({{37,11},{11,37}}, 3.2f); break;
        case EDominoPresentationGlyph::Copy:
            Shape({16,14},{24,28},4,false); Line({{10,32},{10,8},{30,8}}); break;
        case EDominoPresentationGlyph::Gift:
            Shape({9,20},{30,22},3,false); Line({{6,14},{42,14},{42,20},{6,20},{6,14}}); Line({{24,14},{24,42}});
            Line({{24,14},{17,6},{13,10},{24,14}}); Line({{24,14},{31,6},{35,10},{24,14}}); break;
        case EDominoPresentationGlyph::Bowl:
            Shape({11,12},{8,8},4,true); Shape({20,9},{8,8},4,true); Shape({29,12},{8,8},4,true);
            Line({{5,21},{43,21}}); Line({{6,21},{9,30},{16,37},{32,37},{39,30},{42,21}}); Line({{17,42},{31,42}}); break;
        case EDominoPresentationGlyph::Hookah:
            Line({{18,10},{30,10},{27,4},{21,4},{18,10}}); Line({{15,15},{33,15}}); Line({{24,10},{24,27}});
            Line({{18,27},{30,27},{34,34},{30,42},{18,42},{14,34},{18,27}}); Line({{24,21},{35,19},{41,25},{41,40}}); break;
        case EDominoPresentationGlyph::Tag:
            Line({{6,14},{31,14},{43,24},{31,34},{6,34},{6,14}}); Shape({11,21},{6,6},3,false); break;
        case EDominoPresentationGlyph::Clipboard:
            Shape({10,8},{28,36},4,false); Line({{18,5},{30,5},{30,11},{18,11},{18,5}});
            Line({{16,20},{32,20}}); Line({{16,27},{32,27}}); Line({{16,34},{26,34}}); break;
        }
        return Layer + 1;
    }
private:
    EDominoPresentationGlyph Glyph;
    float Size = 40.f;
    FLinearColor Tint = FLinearColor::White;
};

void UDominoPresentationGlyphWidget::Configure(EDominoPresentationGlyph InGlyph, float InSize, FLinearColor InTint)
{
    Glyph = InGlyph; Size = InSize; Tint = InTint;
}

TSharedRef<SWidget> UDominoPresentationGlyphWidget::RebuildWidget()
{
    return SNew(SDominoPresentationGlyph).Glyph(Glyph).Size(Size).Tint(Tint);
}
