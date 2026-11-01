#include "DominoInitial13Scenarios.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominoDealer.h"

FString FDominoInitial13ScenarioResult::ToDisplayString() const
{
    return FString::Printf(TEXT("%s · %s\nGiriş: %s\nGözlənilən: %s\nFaktiki: %s\nSəbəb: %s"),
        *TestId,*Status,*Input,*Expected,*Actual,*Reason);
}

FString DominoInitial13Scenarios::DescribeState(const FDominoInitial13PointRule& Model, const FDominoSetScoreState& Scores)
{
    return FString::Printf(TEXT("Rəsmi A/B %d:%d · xəyali komanda %s · xal %d · sayğac %d/3 · mərhələ %s · başlanğıc %s"),
        Scores.GetTeamAScore(),Scores.GetTeamBScore(),Model.GetPhantomTeam()==INDEX_NONE?TEXT("—"):Model.GetPhantomTeam()==0?TEXT("A"):TEXT("B"),
        Model.GetPhantomPoints(),Model.GetConsecutiveHands(),Model.IsActive()?TEXT("AKTİV"):TEXT("TAMAMLANIB"),Model.IsActive()?TEXT("[1|1]"):TEXT("NORMAL"));
}

FDominoInitial13ScenarioResult DominoInitial13Scenarios::Run(int32 Index,
    FDominoInitial13PointRule& Model, FDominoSetScoreState& Scores)
{
    struct FCase { const TCHAR* Input; TArray<FIntPoint> Hands; int32 A,B,Team,Points,Count; bool Active; };
    const FCase Cases[] = {
        {TEXT("A:12 → A:10 → A:13"),{{0,12},{0,10},{0,13}},35,0,INDEX_NONE,0,0,false},
        {TEXT("A:12 → A:10 → A:9"),{{0,12},{0,10},{0,9}},0,0,INDEX_NONE,0,0,true},
        {TEXT("A:12 → A:10 → B:8"),{{0,12},{0,10},{1,8}},0,0,1,8,1,true},
        {TEXT("A:12 → A:10 → B:8 → B:13"),{{0,12},{0,10},{1,8},{1,13}},0,21,INDEX_NONE,0,0,false},
        {TEXT("A:8 → A:7 → A:6"),{{0,8},{0,7},{0,6}},0,0,INDEX_NONE,0,0,true},
        {TEXT("A:13"),{{0,13}},13,0,INDEX_NONE,0,0,false},
        {TEXT("64 yeni qanuni paylama → [1|1] sahibi; A:13 → normal başlanğıc"),{{0,13}},13,0,INDEX_NONE,0,0,false}
    };
    FDominoInitial13ScenarioResult Result;
    Result.TestId=FString::Printf(TEXT("GAME003.SCENARIO.%02d"),Index+1);
    Result.TimestampUTC=FDateTime::UtcNow().ToIso8601();
    if (Index<0 || Index>=Count) { Result.Status=TEXT("BLOCKED"); Result.Reason=TEXT("Naməlum ssenari"); return Result; }
    const auto& Case=Cases[Index];
    Result.Input=Case.Input;
    Scores.Reset(); Model.ResetForNewMatch();
    bool bOpeningVerified=true;
    TArray<TArray<FDominoTile>> LastHands;
    if (Index==6)
    {
        TSet<int32> Holders;
        for (int32 Seed=1;Seed<=64;++Seed)
        {
            FRandomStream Random(Seed);
            const auto Deal=FDominoDealer::DealStandardSet(Random);
            FDominoHandStartState Normal; Normal.PrepareNextHand(0);
            const auto Start=Model.ResolveStart(Normal,Deal.Hands);
            bOpeningVerified &= Deal.IsSuccess() && Start.IsSuccess() && Start.bMandatoryStartingDouble
                && Start.RequiredStartingDouble.IsSet() && Start.RequiredStartingDouble.GetValue()==FDominoTile(1,1)
                && Deal.Hands.IsValidIndex(Start.StartingPlayerIndex)
                && Deal.Hands[Start.StartingPlayerIndex].Contains(FDominoTile(1,1));
            Holders.Add(Start.StartingPlayerIndex); LastHands=Deal.Hands;
        }
        bOpeningVerified &= Holders.Num()==4;
        Result.Trace=FString::Printf(TEXT("64 qanuni paylama; [1|1] sahibləri %d fərqli yerə yayıldı.\n"),Holders.Num());
    }
    bool bAccepted=true;
    int64 HandId=0;
    for (const auto& Hand:Case.Hands)
    {
        FDominoHandOutcome Outcome; Outcome.Type=EDominoHandOutcomeType::NormalWin;
        Outcome.WinningTeam=static_cast<EDominoTeam>(Hand.X); Outcome.BaseAward=Hand.Y; Outcome.FinalAwardedPoints=Hand.Y;
        bAccepted &= Model.ApplyCompletedHand(Outcome,++HandId,Scores).IsSuccess();
        Result.Trace += FString::Printf(TEXT("Əl %lld: %s. %s\n"),HandId,*DescribeState(Model,Scores),FDominoInitial13PointRule::DescribeTransition(Model.GetLastTransition()));
    }
    if (Index==6)
    {
        FDominoHandStartState Normal; Normal.PrepareNextHand(2);
        const auto Restored=Model.ResolveStart(Normal,LastHands);
        bOpeningVerified &= Restored.IsSuccess() && !Restored.bMandatoryStartingDouble && !Restored.RequiredStartingDouble.IsSet() && Restored.StartingPlayerIndex==2;
        Normal.PrepareNewSet();
        const auto NextSet=Model.ResolveStart(Normal,LastHands);
        bOpeningVerified &= NextSet.IsSuccess() && NextSet.RequiredStartingDouble.IsSet() && NextSet.RequiredStartingDouble.GetValue()==FDominoTile(2,2);
        Result.Trace += TEXT("Mərhələ bitdikdən sonra əvvəlki qalib və növbəti setin [2|2] dövrü yoxlanıldı.\n");
    }
    Result.Expected=FString::Printf(TEXT("Rəsmi A/B %d:%d · xəyali komanda %s · xal %d · sayğac %d/3 · mərhələ %s · başlanğıc %s"),
        Case.A,Case.B,Case.Team==INDEX_NONE?TEXT("—"):Case.Team==0?TEXT("A"):TEXT("B"),Case.Points,Case.Count,Case.Active?TEXT("AKTİV"):TEXT("TAMAMLANIB"),Case.Active?TEXT("[1|1]"):TEXT("NORMAL"));
    Result.Actual=DescribeState(Model,Scores);
    Result.Status=bAccepted && bOpeningVerified && Result.Expected==Result.Actual?TEXT("PASS"):TEXT("FAIL");
    Result.Reason=Result.IsPass()?TEXT("Gözlənilən və faktiki vəziyyət eynidir; rəsmi oyunla eyni saf xal məntiqi işlədildi")
        :!bAccepted?TEXT("Xal keçidi rədd edildi"):!bOpeningVerified?TEXT("Başlanğıc tələbi və ya qanuni paylama yoxlaması uğursuzdur"):TEXT("Gözlənilən və faktiki vəziyyət fərqlidir");
    return Result;
}
#endif
