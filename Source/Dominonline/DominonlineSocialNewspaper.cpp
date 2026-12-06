// Weekly friend newspaper ("Həftəlik dost qəzeti") and "Bizim stol" (named friend tables): parsers and copy.
// Headline copy first drafted by Gemini, reviewed and adjusted by Claude.
#include "DominonlineSocialTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    bool KnownKind(const FString& Kind)
    {
        return Kind == TEXT("master_of_week") || Kind == TEXT("best_pair") || Kind == TEXT("revenge")
            || Kind == TEXT("streak") || Kind == TEXT("my_rivalry") || Kind == TEXT("most_active");
    }
    bool Person(const TSharedPtr<FJsonObject>& O, FString& Id, FString& Name, const TCHAR* IdField = TEXT("id"))
    {
        if (!O || !O->TryGetStringField(IdField, Id) || !DominonlineSocialProtocol::ValidId(Id)) return false;
        Id.ToLowerInline();
        // A profile without any name comes back as null: keep the item, show a neutral name.
        if (!O->TryGetStringField(TEXT("name"), Name) || Name.TrimStartAndEnd().IsEmpty()) Name = TEXT("?");
        Name = Name.TrimStartAndEnd().Left(32);
        return true;
    }
    bool Count(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, int32& Out)
    {
        double Value = 0;
        if (!O->HasTypedField<EJson::Number>(Field) || !O->TryGetNumberField(Field, Value) || !FMath::IsFinite(Value)
            || Value < 0 || Value > 100000 || FMath::FloorToDouble(Value) != Value) return false;
        Out = int32(Value); return true;
    }
}

bool DominonlineSocialProtocol::ParseFriendNewspaper(const FString& Json, TArray<FDominonlineNewsItem>& Out)
{
    const TSharedPtr<FJsonObject> Root = Object(Json);
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("items"), Items) || !Items || Items->Num() > 6) return false;
    TArray<FDominonlineNewsItem> Parsed;
    for (const auto& Value : *Items)
    {
        if (!Value || Value->Type != EJson::Object) return false;
        const TSharedPtr<FJsonObject> O = Value->AsObject();
        FDominonlineNewsItem Item;
        if (!O->TryGetStringField(TEXT("kind"), Item.Kind) || !KnownKind(Item.Kind)) return false;
        if (!O->HasTypedField<EJson::Object>(TEXT("a")) || !Person(O->GetObjectField(TEXT("a")), Item.AId, Item.AName)) return false;
        const bool bPair = Item.Kind == TEXT("best_pair") || Item.Kind == TEXT("revenge") || Item.Kind == TEXT("my_rivalry");
        if (bPair != O->HasTypedField<EJson::Object>(TEXT("b"))) return false;
        if (bPair && !Person(O->GetObjectField(TEXT("b")), Item.BId, Item.BName)) return false;
        if (!Count(O, TEXT("n"), Item.N) || !Count(O, TEXT("m"), Item.M)) return false;
        Parsed.Add(MoveTemp(Item));
    }
    Out = MoveTemp(Parsed); return true;
}

bool DominonlineSocialProtocol::ParseFriendTables(const FString& Json, TArray<FDominonlineFriendTable>& Out)
{
    const TSharedPtr<FJsonObject> Root = Object(Json);
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("tables"), Rows) || !Rows || Rows->Num() > 3) return false;
    TArray<FDominonlineFriendTable> Parsed;
    for (const auto& Value : *Rows)
    {
        if (!Value || Value->Type != EJson::Object) return false;
        const TSharedPtr<FJsonObject> O = Value->AsObject();
        FDominonlineFriendTable Table; FString Role; double Last = 0;
        if (!O->TryGetStringField(TEXT("id"), Table.Id) || !ValidId(Table.Id) || !O->TryGetStringField(TEXT("name"), Table.Name)
            || CleanTableName(Table.Name).IsEmpty() || !Count(O, TEXT("matches"), Table.Matches)) return false;
        Table.Id.ToLowerInline();
        Table.bOwner = O->TryGetStringField(TEXT("my_role"), Role) && Role == TEXT("owner");
        if (O->TryGetNumberField(TEXT("last_played"), Last) && FMath::IsFinite(Last) && Last > 0) Table.LastPlayedMs = int64(Last);
        const TArray<TSharedPtr<FJsonValue>>* Members = nullptr;
        if (!O->TryGetArrayField(TEXT("members"), Members) || !Members || Members->IsEmpty() || Members->Num() > 4) return false;
        for (const auto& MemberValue : *Members)
        {
            if (!MemberValue || MemberValue->Type != EJson::Object) return false;
            const TSharedPtr<FJsonObject> MO = MemberValue->AsObject();
            FDominonlineFriendTableMember Member; FString MemberRole;
            if (!Person(MO, Member.UserId, Member.Name, TEXT("user_id")) || !Count(MO, TEXT("wins"), Member.Wins) || !Count(MO, TEXT("games"), Member.Games)
                || Member.Wins > Member.Games || Member.Games > Table.Matches) return false;
            Member.bOwner = MO->TryGetStringField(TEXT("role"), MemberRole) && MemberRole == TEXT("owner");
            MO->TryGetBoolField(TEXT("me"), Member.bMe);
            Table.Members.Add(MoveTemp(Member));
        }
        Parsed.Add(MoveTemp(Table));
    }
    Out = MoveTemp(Parsed); return true;
}

FString DominonlineSocialProtocol::CleanTableName(const FString& Name)
{
    FString Clean = Name.TrimStartAndEnd();
    while (Clean.ReplaceInline(TEXT("  "), TEXT(" ")) > 0) {}
    if (Clean.Len() < 3 || Clean.Len() > 24) return FString();
    static const FString Letters = TEXT("ƏəĞğIıİiÖöÜüÇçŞş");
    bool bLetter = false;
    for (const TCHAR C : Clean)
    {
        const bool bAscii = (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z');
        const bool bAz = Letters.Contains(FString::Chr(C), ESearchCase::CaseSensitive);
        bLetter |= bAscii || bAz;
        if (!bAscii && !bAz && !(C >= '0' && C <= '9') && C != ' ' && C != '.' && C != '\'' && C != '-') return FString();
    }
    const FString Lower = Clean.ToLower();
    for (const TCHAR* Staff : { TEXT("admin"), TEXT("moderator"), TEXT("dominonline"), TEXT("support"), TEXT("official") })
        if (Lower.Contains(Staff)) return FString();
    return bLetter ? Clean : FString();
}

FString DominoFriendNewspaperHeadline(const FDominonlineNewsItem& Item, const FString& MyId, bool bAz, FString& OutBody)
{
    OutBody.Reset();
    const bool bAIsMe = !MyId.IsEmpty() && Item.AId.Equals(MyId, ESearchCase::IgnoreCase);
    const bool bBIsMe = !MyId.IsEmpty() && Item.BId.Equals(MyId, ESearchCase::IgnoreCase);
    const TCHAR* A = *Item.AName;
    const TCHAR* B = *Item.BName;

    if (Item.Kind == TEXT("master_of_week"))
    {
        if (bAIsMe)
        {
            OutBody = (bAz ? FString::Printf(TEXT("%d oyunda %d qələbə — çayçı sənə pulsuz çay süzür!"), bAz ? Item.M : Item.N, bAz ? Item.N : Item.M) : FString::Printf(TEXT("%d wins in %d games — tea is on the house!"), bAz ? Item.M : Item.N, bAz ? Item.N : Item.M));
            return bAz ? TEXT("Həftənin ustası sənsən!") : TEXT("You are the master of the week!");
        }
        OutBody = (bAz ? FString::Printf(TEXT("%s %d oyunda %d qələbə ilə kafeni ələ aldı."), A, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M) : FString::Printf(TEXT("%s ruled the cafe with %d wins in %d games."), A, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M));
        return (bAz ? FString::Printf(TEXT("Həftənin ustası: %s"), A) : FString::Printf(TEXT("Master of the week: %s"), A));
    }
    if (Item.Kind == TEXT("best_pair"))
    {
        if (bAIsMe || bBIsMe)
        {
            const TCHAR* Partner = bAIsMe ? B : A;
            OutBody = (bAz ? FString::Printf(TEXT("%s ilə birlikdə %d oyunda %d qələbə — çay soyumadı!"), Partner, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M) : FString::Printf(TEXT("With %s: %d wins in %d games together!"), Partner, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M));
            return (bAz ? FString::Printf(TEXT("Sən və %s: qızıl cütlük"), Partner) : FString::Printf(TEXT("You & %s: golden duo"), Partner));
        }
        OutBody = (bAz ? FString::Printf(TEXT("%s və %s birlikdə %d oyunda %d qələbə qazandı."), A, B, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M) : FString::Printf(TEXT("%s & %s won %d of %d games together."), A, B, bAz ? Item.M : Item.N, bAz ? Item.N : Item.M));
        return (bAz ? FString::Printf(TEXT("Həftənin cütlüyü: %s və %s"), A, B) : FString::Printf(TEXT("Duo of the week: %s & %s"), A, B));
    }
    if (Item.Kind == TEXT("revenge"))
    {
        OutBody = (bAz ? FString::Printf(TEXT("Son görüşdə qalib sən oldun. %s ilə həftəlik hesab %d:%d."), B, Item.N, Item.M) : FString::Printf(TEXT("You won the latest meeting. This week vs %s: %d-%d."), B, Item.N, Item.M));
        return (bAz ? FString::Printf(TEXT("Revanş alındı: %s!"), B) : FString::Printf(TEXT("Sweet revenge on %s!"), B));
    }
    if (Item.Kind == TEXT("streak"))
    {
        if (bAIsMe)
        {
            OutBody = (bAz ? FString::Printf(TEXT("Ardıcıl %d qələbə — bütün kafe sənə baxır!"), Item.N) : FString::Printf(TEXT("%d straight wins — the whole cafe is watching!"), Item.N));
            return (bAz ? FString::Printf(TEXT("Səni saxlamaq olmur: %d seriya!"), Item.N) : FString::Printf(TEXT("You are on fire: %d in a row!"), Item.N));
        }
        OutBody = (bAz ? FString::Printf(TEXT("%s ardıcıl %d oyun uddu, çayçı heyrətdədir."), A, Item.N) : FString::Printf(TEXT("%s won %d in a row — the tea master is amazed."), A, Item.N));
        return (bAz ? FString::Printf(TEXT("%s od püskürür: %d seriya"), A, Item.N) : FString::Printf(TEXT("%s is on fire: %d streak"), A, Item.N));
    }
    if (Item.Kind == TEXT("my_rivalry"))
    {
        if (Item.N > Item.M)
        {
            OutBody = (bAz ? FString::Printf(TEXT("%s ilə bu həftə hesab %d:%d — sən öndəsən."), B, Item.N, Item.M) : FString::Printf(TEXT("You lead %s %d-%d this week."), B, Item.N, Item.M));
            return (bAz ? FString::Printf(TEXT("%s qarşısında öndəsən!"), B) : FString::Printf(TEXT("You lead against %s!"), B));
        }
        if (Item.N < Item.M)
        {
            OutBody = (bAz ? FString::Printf(TEXT("%s ilə hesab %d:%d — revanş vaxtıdır!"), B, Item.N, Item.M) : FString::Printf(TEXT("You trail %s %d-%d — time for a comeback!"), B, Item.N, Item.M));
            return (bAz ? FString::Printf(TEXT("%s hələ ki öndədir"), B) : FString::Printf(TEXT("%s leads the rivalry"), B));
        }
        OutBody = (bAz ? FString::Printf(TEXT("%s ilə %d:%d — kafe həlledici oyunu gözləyir."), B, Item.N, Item.M) : FString::Printf(TEXT("Against %s it's %d-%d — time for a decider!"), B, Item.N, Item.M));
        return (bAz ? FString::Printf(TEXT("%s ilə bərabərlik!"), B) : FString::Printf(TEXT("All square with %s!"), B));
    }
    if (Item.Kind == TEXT("most_active"))
    {
        if (bAIsMe)
        {
            OutBody = (bAz ? FString::Printf(TEXT("Bu həftə %d oyun — çayçı stəkan çatdıra bilmir!"), Item.N) : FString::Printf(TEXT("You played %d games — the kettle never cooled!"), Item.N));
            return bAz ? TEXT("Bu həftə masadan durmadın!") : TEXT("Cafe regular of the week: you!");
        }
        OutBody = (bAz ? FString::Printf(TEXT("%s bu həftə %d oyunla masanın sakini oldu."), A, Item.N) : FString::Printf(TEXT("%s played %d games — practically lives here."), A, Item.N));
        return (bAz ? FString::Printf(TEXT("Kafenin daimi qonağı: %s"), A) : FString::Printf(TEXT("Cafe regular: %s"), A));
    }
    return FString();
}
