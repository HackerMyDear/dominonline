#pragma once
#include <array>
#include <cmath>
#include <limits>

// Deliberately independent of gameplay state, wall clocks and network receipts.
namespace DominoQuickReaction
{
    inline bool IsValidId(int Id) { return Id >= 0 && Id < 8; }
    class RateLimiter
    {
        struct SeatWindow { std::array<double, 5> Times{}; int Count = 0; double Last = -1e100; };
        std::array<SeatWindow, 4> Seats{};
    public:
        bool TryAccept(int Seat, double Now)
        {
            if (Seat < 0 || Seat >= 4 || !std::isfinite(Now) || Now < 0) return false;
            auto& Window = Seats[Seat];
            if (Now < Window.Last || Now - Window.Last < 2.0) return false;
            int Kept = 0;
            for (int I = 0; I < Window.Count; ++I)
                if (Now - Window.Times[I] < 30.0) Window.Times[Kept++] = Window.Times[I];
            Window.Count = Kept;
            if (Kept == 5) return false;
            Window.Times[Window.Count++] = Now; Window.Last = Now;
            return true;
        }
    };
    struct BotObservation
    {
        int Hand = -1, Pass = -1, Result = -1;
        bool Used = false;
        bool Observe(int InHand, int InPass, int InResult, int /*LastPassSeat*/, bool TeammateClosed, bool OpponentPassed)
        {
            const bool NewHand = Hand != InHand;
            if (NewHand) { Hand = InHand; Used = false; }
            const bool Event = (InPass != Pass && OpponentPassed) || (InResult != Result && TeammateClosed);
            Pass = InPass; Result = InResult;
            if (Used || !Event) return false;
            Used = true; return true;
        }
    };
}
