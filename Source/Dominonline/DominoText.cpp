#include "DominoText.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Internationalization/Regex.h"

namespace
{
    struct FEntry { const TCHAR* English; const TCHAR* Azerbaijani; };
    const FEntry Entries[] = {
#include "DominoTextCatalog.inl"
#include "DominoTextCatalogSocial.inl"
#include "DominoTextCatalogAds.inl"
#include "DominoTextCatalogAdsUi.inl"
#include "DominoTextCatalogWave4.inl"
#include "DominoTextCatalogUi.inl"
#include "DominoTextCatalogUiResults.inl"
#include "DominoTextCatalogRejoin.inl"
#include "DominoTextCatalogSafety.inl"
#include "DominoTextCatalogEconomy.inl"
#include "DominoTextCatalogAccount.inl"
#include "DominoTextCatalogAdmin.inl"
#include "DominoTextCatalogFun.inl"
    };
    // FString's default equality ignores case. Authored labels such as YOUR
    // TURN and Your turn require distinct translations and capitalization.
    struct FAuthoredTextKeys : TDefaultMapHashableKeyFuncs<FString,FPolyglotTextData,false>
    {
        static bool Matches(KeyInitType A,KeyInitType B) { return A.Equals(B,ESearchCase::CaseSensitive); }
    };
    using FTextCatalogue = TMap<FString,FPolyglotTextData,FDefaultSetAllocator,FAuthoredTextKeys>;
    FTextCatalogue& Catalogue()
    {
        static FTextCatalogue Data;
        if(Data.IsEmpty())
        {
            int32 Index=0;
            for(const FEntry& Entry:Entries)
            {
                if (FCString::Strcmp(Entry.English,Entry.Azerbaijani)==0 && Data.Contains(Entry.English)) continue;
                FString English=Entry.English;
                if(English==TEXT("HOW TO PLAY GUIDE")) English=TEXT("Four players form two teams. Your partner sits opposite you.\n\nSelect a tile, then tap its highlighted destination. Match an open end. You must play a legal tile when available. With no legal move, double-tap the empty table or use Pass; the timer can also pass automatically. This ruleset has no stock to draw from.\n\nEmpty your hand or win a blocked hand to score the opponents' remaining points. Reach 101 to win a set and the target number of sets to win the match.\n\nOrbit on empty areas with one finger. Pinch and pan with two fingers. Menu provides Fit Table and Reset Camera.");
                if(English==TEXT("CAMERA AND SOUND GUIDE")) English=TEXT("Choose sound and language below. This device remembers them.\n\nTap a tile, then its highlighted destination. Table view looks down at play; Seated view lets you look around. Orbit on empty areas with one finger, pinch and pan with two. The game menu can fit the entire chain or reset the camera.\n\nOn desktop, V changes views, A/D look around and R recenters.");
                FPolyglotTextData P(ELocalizedTextSourceCategory::Game,TEXT("Dominonline"),FString::FromInt(Index++),DominoText::OrderedFormat(English),TEXT("en"));
                P.AddLocalizedString(TEXT("en"),DominoText::OrderedFormat(English)); P.AddLocalizedString(TEXT("az"),DominoText::OrderedFormat(Entry.Azerbaijani));
                P.AddLocalizedString(TEXT("az-Latn"),DominoText::OrderedFormat(Entry.Azerbaijani));
                FTextLocalizationManager::Get().RegisterPolyglotTextData(P);
                // Hold all display strings from initialization. A later widget must
                // reuse the live culture-switched text rather than register it again.
                P.GetText();
                Data.Add(Entry.English,P);
            }
            // Install reverse-language aliases only after native keys, and keep
            // the first canonical wording. A later enum/title-case alias must
            // not replace COSMETICS or a human-readable English phase label.
            for(const FEntry& Entry:Entries)
                if(!Data.Contains(Entry.Azerbaijani))
                    if(const auto* Native=Data.Find(Entry.English)) {const auto Copy=*Native;Data.Add(Entry.Azerbaijani,Copy);}
        }
        return Data;
    }
    // A bounded bridge for legacy FString-based callers. Widgets retain the
    // FText format history, so visible formatted labels/errors switch culture
    // without being recreated. Arguments remain literal player/numeric data.
    TMap<FString,FText>& FormattedTexts(){static TMap<FString,FText> Data;return Data;}
}

void DominoText::Initialize(const FString& Path)
{
    Catalogue(); FString Language=TEXT("az");
    if(GConfig && !Path.IsEmpty()) GConfig->GetString(TEXT("Dominonline.Localization"),TEXT("Language"),Language,Path);
    FString CommandLanguage;
    if (FParse::Value(FCommandLine::Get(),TEXT("culture="),CommandLanguage) && (CommandLanguage==TEXT("en") || CommandLanguage==TEXT("az"))) Language=CommandLanguage;
    SetLanguage(Language==TEXT("en")?TEXT("en"):TEXT("az"),FString());
}
bool DominoText::SetLanguage(const FString& Language,const FString& Path)
{
    if(Language!=TEXT("en")&&Language!=TEXT("az")) return false;
    Catalogue(); if(!FInternationalization::Get().SetCurrentLanguageAndLocale(Language)) return false;
#if WITH_EDITOR
    if (GIsEditor) FTextLocalizationManager::Get().EnableGameLocalizationPreview(Language);
#endif
    FTextLocalizationManager::Get().WaitForAsyncTasks();
    if(GConfig&&!Path.IsEmpty()){GConfig->SetString(TEXT("Dominonline.Localization"),TEXT("Language"),*Language,Path);GConfig->Flush(false,Path);}
    return true;
}
FString DominoText::GetLanguage(){return FInternationalization::Get().GetCurrentLanguage()->GetName().StartsWith(TEXT("az"))?TEXT("az"):TEXT("en");}
FText DominoText::Text(const FString& Authored)
{
    if(const auto* P=Catalogue().Find(Authored)) return P->GetText();
    if(const auto* P=FormattedTexts().Find(Authored)) return *P;
    const FString Recovery=TEXT(" Bağlantı bərpa olunanda sessiya avtomatik yenidən yoxlanacaq.");
    if(Authored.EndsWith(Recovery) && Catalogue().Contains(Authored.LeftChop(Recovery.Len())))
        return FText::Format(FText::FromString(TEXT("{0}{1}")),Text(Authored.LeftChop(Recovery.Len())),Text(Recovery));
    // Protocol validation returns some numeric messages already formatted.
    // Match only complete authored numeric templates; player text is never searched.
    if(Authored.Contains(TEXT("Parol ")))
        for(const auto& Pair:Catalogue())
        {
            if(!Pair.Key.StartsWith(TEXT("Parol ")) || !Pair.Key.Contains(TEXT("%d"))) continue;
            FString Pattern=Pair.Key.Replace(TEXT("%d"),TEXT("([0-9]+)"));
            FRegexMatcher Match(FRegexPattern(TEXT("^")+Pattern+TEXT("$")),Authored);
            if(Match.FindNext()) return FText::Format(Pair.Value.GetText(),FText::FromString(Match.GetCaptureGroup(1)));
        }
    return FText::FromString(Authored);
}
FString DominoText::String(const FString& Authored){return Text(Authored).ToString();}
bool DominoText::HasTranslation(const FString& Authored){return Catalogue().Contains(Authored);}

FString DominoText::FormatLive(const FString& Authored,const FStringFormatOrderedArguments& Arguments)
{
    FFormatOrderedArguments Values;
    for(const auto& Argument:Arguments)
        Values.Add(FText::FromString(FString::Format(TEXT("{0}"),FStringFormatOrderedArguments{Argument})));
    const FText Pattern=HasTranslation(Authored)?Text(Authored):FText::FromString(OrderedFormat(Authored));
    const FText Formatted=FText::Format(Pattern,Values);
    const FString Result=Formatted.ToString();
    auto& Cache=FormattedTexts();if(Cache.Num()>=4096)Cache.Reset();Cache.Add(Result,Formatted);
    return Result;
}

FString DominoText::OrderedFormat(const FString& Pattern)
{
    FString Result; int32 Argument=0;
    for(int32 I=0;I<Pattern.Len();++I)
    {
        if(Pattern[I]!=TEXT('%')) {Result.AppendChar(Pattern[I]);continue;}
        if(I+1<Pattern.Len()&&Pattern[I+1]==TEXT('%')){Result.AppendChar(TEXT('%'));++I;continue;}
        int32 End=I+1;
        while(End<Pattern.Len()&&FCString::Strchr(TEXT("0123456789.+-#hlz"),Pattern[End])) ++End;
        if(End>=Pattern.Len()||!FCString::Strchr(TEXT("dsfiuxXg"),Pattern[End])){Result.AppendChar(Pattern[I]);continue;}
        Result+=TEXT("{")+FString::FromInt(Argument++)+TEXT("}"); I=End;
    }
    return Result;
}
