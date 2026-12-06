#include "DominoClubsTypes.h"

#include "DominoText.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
    TSharedPtr<FJsonObject> Parse(const FString& Json)
    {
        TSharedPtr<FJsonObject> Object;
        const auto Reader = TJsonReaderFactory<>::Create(Json);
        return FJsonSerializer::Deserialize(Reader, Object) ? Object : nullptr;
    }
    int32 Int(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
    {
        double Value = 0.;
        return O && O->TryGetNumberField(Field, Value) ? int32(FMath::Clamp(Value, -2147483647., 2147483647.)) : 0;
    }
    int64 Int64(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
    {
        double Value = 0.;
        return O && O->TryGetNumberField(Field, Value) ? int64(Value) : 0;
    }
    FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
    {
        FString Value;
        return O && O->TryGetStringField(Field, Value) ? Value : FString();
    }
    bool ParseCard(const TSharedPtr<FJsonObject>& O, FDominoClubCard& Out)
    {
        if (!O) return false;
        Out.Id = Str(O, TEXT("id")).ToLower();
        Out.Name = Str(O, TEXT("name"));
        Out.City = Str(O, TEXT("city"));
        Out.Emblem = FMath::Clamp(Int(O, TEXT("emblem")), 0, DominoClubsProtocol::EmblemCount - 1);
        Out.Color = FMath::Clamp(Int(O, TEXT("color")), 0, DominoClubsProtocol::ColorCount - 1);
        Out.Motto = FMath::Clamp(Int(O, TEXT("motto")), 0, DominoClubsProtocol::MottoCount - 1);
        Out.Members = FMath::Max(0, Int(O, TEXT("members")));
        Out.WeekPoints = FMath::Max(0, Int(O, TEXT("week_points")));
        Out.Rank = FMath::Max(0, Int(O, TEXT("rank")));
        const TSharedPtr<FJsonObject>* Trophies = nullptr;
        if (O->TryGetObjectField(TEXT("trophies"), Trophies) && Trophies)
        {
            Out.Trophies.Gold = Int(*Trophies, TEXT("gold"));
            Out.Trophies.Silver = Int(*Trophies, TEXT("silver"));
            Out.Trophies.Bronze = Int(*Trophies, TEXT("bronze"));
            Out.Trophies.City = Int(*Trophies, TEXT("city"));
            Out.Trophies.Samovar = Int(*Trophies, TEXT("samovar"));
            Out.Trophies.FullTable = Int(*Trophies, TEXT("full_table"));
        }
        return !Out.Id.IsEmpty() && !Out.Name.IsEmpty();
    }
    FString Write(const TSharedRef<FJsonObject>& Body)
    {
        FString Out;
        const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
        FJsonSerializer::Serialize(Body, Writer);
        return Out;
    }
    bool IsNameChar(TCHAR C)
    {
        if ((C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9')) return true;
        static const FString Extra = TEXT("ƏəĞğıİÖöÜüÇçŞş .'-");
        int32 Index = INDEX_NONE;
        return Extra.FindChar(C, Index);
    }
    bool IsLetter(TCHAR C)
    {
        return (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || FString(TEXT("ƏəĞğıİÖöÜüÇçŞş")).Contains(FString::Chr(C));
    }
}

bool DominoClubsProtocol::ParseMemories(const FString& Json, FDominoClubMemories& Out)
{
    const auto Root = Parse(Json);
    if (!Root || Root->HasField(TEXT("error")) || !Root->HasField(TEXT("club"))) return false;
    FDominoClubMemories M;
    M.bValid = true;
    const TSharedPtr<FJsonObject>* Club = nullptr;
    if (!Root->TryGetObjectField(TEXT("club"), Club) || !Club) { Out = MoveTemp(M); return true; }
    M.bHasClub = true;
    M.ClubName = Str(*Club, TEXT("name"));
    const TSharedPtr<FJsonObject>* Totals = nullptr;
    if (Root->TryGetObjectField(TEXT("totals"), Totals) && Totals)
    {
        M.Matches = FMath::Max(0, Int(*Totals, TEXT("matches")));
        M.Wins = FMath::Clamp(Int(*Totals, TEXT("wins")), 0, M.Matches);
    }
    const TSharedPtr<FJsonObject>* Plaque = nullptr;
    if (Root->TryGetObjectField(TEXT("plaque"), Plaque) && Plaque)
    {
        M.PlaqueName = Str(*Plaque, TEXT("name")).Left(32);
        M.PlaqueGames = FMath::Max(0, Int(*Plaque, TEXT("games")));
        M.bHasPlaque = !M.PlaqueName.IsEmpty() && M.PlaqueGames > 0;
    }
    auto Names = [](const TSharedPtr<FJsonObject>& O, const TCHAR* Field, TArray<FString>& OutNames)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (O->TryGetArrayField(Field, Values))
            for (const auto& V : *Values)
                if (FString Name; V && V->TryGetString(Name) && !Name.IsEmpty() && OutNames.Num() < 4) OutNames.Add(Name.Left(32));
    };
    const TArray<TSharedPtr<FJsonValue>>* Frames = nullptr;
    if (Root->TryGetArrayField(TEXT("frames"), Frames))
        for (const auto& V : *Frames)
        {
            const auto F = V ? V->AsObject() : nullptr;
            if (!F || M.Frames.Num() >= 3) continue;
            FDominoClubMemoryFrame Frame;
            Frame.MatchId = Str(F, TEXT("match_id"));
            Frame.AtMs = Int64(F, TEXT("at"));
            Names(F, TEXT("winners"), Frame.Winners);
            Names(F, TEXT("opponents"), Frame.Opponents);
            if (!Frame.Winners.IsEmpty()) M.Frames.Add(MoveTemp(Frame));
        }
    const TArray<TSharedPtr<FJsonValue>>* Trophies = nullptr;
    if (Root->TryGetArrayField(TEXT("trophies"), Trophies))
        for (const auto& V : *Trophies)
        {
            const auto T = V ? V->AsObject() : nullptr;
            if (!T || M.Trophies.Num() >= 8) continue;
            FDominoClubMemoryTrophy Trophy;
            Trophy.Kind = Str(T, TEXT("kind"));
            Trophy.WeekStart = Str(T, TEXT("week_start"));
            Trophy.Name = Str(T, TEXT("name")).Left(32);
            Trophy.Points = FMath::Max(0, Int(T, TEXT("points")));
            if (!TrophyLabel(Trophy.Kind).IsEmpty()) M.Trophies.Add(MoveTemp(Trophy));
        }
    Out = MoveTemp(M);
    return true;
}

FString DominoClubsProtocol::ShortDate(const FString& IsoDate)
{
    TArray<FString> Parts;
    if (IsoDate.ParseIntoArray(Parts, TEXT("-")) != 3 || Parts[0].Len() != 4) return IsoDate;
    return Parts[2] + TEXT(".") + Parts[1] + TEXT(".") + Parts[0];
}

bool DominoClubsProtocol::ParseHome(const FString& Json, FDominoClubHome& Out)
{
    const auto Root = Parse(Json);
    if (!Root || Root->HasField(TEXT("error")) || !Root->HasField(TEXT("goals"))) return false;
    FDominoClubHome Home;
    Home.bValid = true;
    for (const auto& Goal : Root->GetArrayField(TEXT("goals"))) Home.Goals.Add(int32(Goal->AsNumber()));
    Home.MaxMembers = FMath::Max(1, Int(Root, TEXT("max_members")));
    Home.WeekEndsAtMs = Int64(Root, TEXT("week_ends_at"));
    Home.CooldownUntilMs = Int64(Root, TEXT("cooldown_until"));
    const TSharedPtr<FJsonObject>* Club = nullptr;
    if (Root->TryGetObjectField(TEXT("club"), Club) && Club && ParseCard(*Club, Home.Club))
    {
        const auto& C = *Club;
        Home.bHasClub = true;
        Home.bOwner = Str(C, TEXT("my_role")) == TEXT("owner");
        Home.WeekMatches = Int(C, TEXT("week_matches"));
        Home.ActiveMembers = Int(C, TEXT("active_members"));
        Home.Rank = Int(C, TEXT("rank"));
        Home.CityRank = Int(C, TEXT("city_rank"));
        Home.Clubs = Int(C, TEXT("clubs"));
        Home.CityClubs = Int(C, TEXT("city_clubs"));
        Home.Club.Rank = Home.Rank;
        const TSharedPtr<FJsonObject>* Last = nullptr;
        if (C->TryGetObjectField(TEXT("last_week"), Last) && Last)
        {
            Home.LastWeekPoints = Int(*Last, TEXT("points"));
            const TArray<TSharedPtr<FJsonValue>>* Kinds = nullptr;
            if ((*Last)->TryGetArrayField(TEXT("trophies"), Kinds))
                for (const auto& Kind : *Kinds) Home.LastWeekTrophies.Add(Kind->AsString());
        }
        const TArray<TSharedPtr<FJsonValue>>* Members = nullptr;
        if (C->TryGetArrayField(TEXT("members"), Members))
            for (const auto& Value : *Members)
            {
                const auto M = Value->AsObject();
                if (!M) continue;
                FDominoClubMember Member;
                Member.UserId = Str(M, TEXT("user_id")).ToLower();
                Member.Name = Str(M, TEXT("name"));
                Member.bOwner = Str(M, TEXT("role")) == TEXT("owner");
                bool bMe = false; M->TryGetBoolField(TEXT("me"), bMe); Member.bMe = bMe;
                Member.WeekPoints = FMath::Max(0, Int(M, TEXT("week_points")));
                if (!Member.UserId.IsEmpty()) Home.Members.Add(MoveTemp(Member));
            }
    }
    Out = MoveTemp(Home);
    return true;
}

bool DominoClubsProtocol::ParseList(const FString& Json, TArray<FDominoClubCard>& Out)
{
    const auto Root = Parse(Json);
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("clubs"), Rows)) return false;
    TArray<FDominoClubCard> Parsed;
    for (const auto& Row : *Rows)
    {
        FDominoClubCard Card;
        if (ParseCard(Row->AsObject(), Card)) Parsed.Add(MoveTemp(Card));
    }
    Out = MoveTemp(Parsed);
    return true;
}

FString DominoClubsProtocol::ErrorCode(const FString& Json)
{
    return Str(Parse(Json), TEXT("error"));
}

FString DominoClubsProtocol::ErrorMessage(const FString& Code)
{
    if (Code == TEXT("club_auth_required")) return TEXT("Sign in with an account to join a club.");
    if (Code == TEXT("club_already_member")) return TEXT("You are already in a club. Leave it first.");
    if (Code == TEXT("club_cooldown")) return TEXT("You left a club recently. You can join again in 12 hours.");
    if (Code == TEXT("club_kicked")) return TEXT("This club removed you. Try another club.");
    if (Code == TEXT("club_full")) return TEXT("This club is full.");
    if (Code == TEXT("club_not_found")) return TEXT("This club no longer exists.");
    if (Code == TEXT("club_name_invalid")) return TEXT("Club name: 3-24 letters, digits or spaces.");
    if (Code == TEXT("club_name_taken")) return TEXT("A club with this name already exists.");
    if (Code == TEXT("club_owner_required")) return TEXT("Only the club head can do this.");
    if (Code == TEXT("club_not_member")) return TEXT("This player is not in your club.");
    return TEXT("Could not reach the clubs. Try again.");
}

const TArray<FString>& DominoClubsProtocol::CityKeys()
{
    static const TArray<FString> Keys = { TEXT("baku"), TEXT("ganja"), TEXT("sumgait"), TEXT("mingachevir"), TEXT("shirvan"),
        TEXT("lankaran"), TEXT("shaki"), TEXT("nakhchivan"), TEXT("quba"), TEXT("shamakhi"), TEXT("gabala"), TEXT("khachmaz"),
        TEXT("yevlakh"), TEXT("masalli"), TEXT("zaqatala"), TEXT("other") };
    return Keys;
}

FString DominoClubsProtocol::CityLabel(const FString& Key)
{
    static const TMap<FString, FString> Labels = {
        {TEXT("baku"), TEXT("City: Baku")}, {TEXT("ganja"), TEXT("City: Ganja")}, {TEXT("sumgait"), TEXT("City: Sumgait")},
        {TEXT("mingachevir"), TEXT("City: Mingachevir")}, {TEXT("shirvan"), TEXT("City: Shirvan")},
        {TEXT("lankaran"), TEXT("City: Lankaran")}, {TEXT("shaki"), TEXT("City: Shaki")},
        {TEXT("nakhchivan"), TEXT("City: Nakhchivan")}, {TEXT("quba"), TEXT("City: Quba")},
        {TEXT("shamakhi"), TEXT("City: Shamakhi")}, {TEXT("gabala"), TEXT("City: Gabala")},
        {TEXT("khachmaz"), TEXT("City: Khachmaz")}, {TEXT("yevlakh"), TEXT("City: Yevlakh")},
        {TEXT("masalli"), TEXT("City: Masalli")}, {TEXT("zaqatala"), TEXT("City: Zaqatala")},
        {TEXT("other"), TEXT("City: Other")} };
    const FString* Label = Labels.Find(Key);
    return Label ? *Label : FString(TEXT("City: Other"));
}

FString DominoClubsProtocol::MottoLabel(int32 Index)
{
    static const TCHAR* Mottos[MottoCount] = {
        TEXT("Our tea is hot, our tiles are heavy."), TEXT("The neighbourhood never loses."),
        TEXT("One more hand, then home."), TEXT("Elders' wisdom, youth's speed."),
        TEXT("Fish is our speciality."), TEXT("We play fair and win loud."),
        TEXT("From the tea house to the top."), TEXT("Sit down, the table is ours.") };
    return Mottos[FMath::Clamp(Index, 0, MottoCount - 1)];
}

FLinearColor DominoClubsProtocol::BannerColor(int32 Index)
{
    // Pomegranate, tea, olive, Caspian, saffron, plum, turquoise, silver.
    static const TCHAR* Hex[ColorCount] = { TEXT("B3283A"), TEXT("8A4B24"), TEXT("6B7F2A"), TEXT("1F6F9A"),
        TEXT("D99A1E"), TEXT("6E3A7E"), TEXT("1E9C8C"), TEXT("9AA3A8") };
    return FLinearColor::FromSRGBColor(FColor::FromHex(Hex[FMath::Clamp(Index, 0, ColorCount - 1)]));
}

FString DominoClubsProtocol::NormalizeName(const FString& Name)
{
    FString Out;
    bool bSpace = false;
    for (const TCHAR C : Name.TrimStartAndEnd())
    {
        if (FChar::IsWhitespace(C)) { bSpace = true; continue; }
        if (bSpace && !Out.IsEmpty()) Out.AppendChar(TEXT(' '));
        bSpace = false;
        Out.AppendChar(C);
    }
    return Out;
}

bool DominoClubsProtocol::IsValidName(const FString& Name)
{
    const FString Clean = NormalizeName(Name);
    if (Clean.Len() < 3 || Clean.Len() > 24) return false;
    bool bLetter = false;
    for (const TCHAR C : Clean)
    {
        if (!IsNameChar(C)) return false;
        bLetter |= IsLetter(C);
    }
    const FString Lower = Clean.ToLower();
    for (const TCHAR* Reserved : { TEXT("admin"), TEXT("moderator"), TEXT("dominonline"), TEXT("support"), TEXT("official") })
        if (Lower.Contains(Reserved)) return false;
    return bLetter;
}

int32 DominoClubsProtocol::NextGoal(const TArray<int32>& Goals, int32 Points)
{
    for (const int32 Goal : Goals) if (Points < Goal) return Goal;
    return 0;
}

int32 DominoClubsProtocol::GoalsReached(const TArray<int32>& Goals, int32 Points)
{
    int32 Count = 0;
    for (const int32 Goal : Goals) if (Points >= Goal) ++Count;
    return Count;
}

FString DominoClubsProtocol::TrophyLabel(const FString& Kind)
{
    if (Kind == TEXT("gold")) return TEXT("Weekly gold cup");
    if (Kind == TEXT("silver")) return TEXT("Weekly silver cup");
    if (Kind == TEXT("bronze")) return TEXT("Weekly bronze cup");
    if (Kind == TEXT("city")) return TEXT("City champion flag");
    if (Kind == TEXT("samovar_1")) return TEXT("Copper samovar");
    if (Kind == TEXT("samovar_2")) return TEXT("Silver samovar");
    if (Kind == TEXT("samovar_3")) return TEXT("Golden samovar");
    if (Kind == TEXT("full_table")) return TEXT("Full table");
    if (Kind == TEXT("mvp")) return TEXT("Master of the week");
    return FString();
}

FString DominoClubsProtocol::TimeLeft(int64 UntilMs, int64 NowMs)
{
    const int64 Minutes = FMath::Max<int64>(0, (UntilMs - NowMs) / 60000);
    const int32 Days = int32(Minutes / 1440), Hours = int32((Minutes % 1440) / 60);
    if (Days > 0) return DominoText::Format(TEXT("%dd %dh left"), Days, Hours);
    return DominoText::Format(TEXT("%dh %dm left"), Hours, int32(Minutes % 60));
}

FString DominoClubsProtocol::CreateBody(const FString& Name, const FString& City, int32 Emblem, int32 Color, int32 Motto)
{
    const auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("p_name"), NormalizeName(Name));
    Body->SetStringField(TEXT("p_city"), City);
    Body->SetNumberField(TEXT("p_emblem"), Emblem);
    Body->SetNumberField(TEXT("p_color"), Color);
    Body->SetNumberField(TEXT("p_motto"), Motto);
    return Write(Body);
}

FString DominoClubsProtocol::ListBody(const FString& City, const FString& Search)
{
    const auto Body = MakeShared<FJsonObject>();
    if (!City.IsEmpty()) Body->SetStringField(TEXT("p_city"), City);
    if (!Search.TrimStartAndEnd().IsEmpty()) Body->SetStringField(TEXT("p_search"), Search.TrimStartAndEnd().Left(24));
    return Write(Body);
}

FString DominoClubsProtocol::IdBody(const TCHAR* Field, const FString& Id)
{
    const auto Body = MakeShared<FJsonObject>();
    Body->SetStringField(Field, Id);
    return Write(Body);
}
