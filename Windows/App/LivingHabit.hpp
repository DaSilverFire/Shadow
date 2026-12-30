#pragma once
#include "Base.hpp"

namespace win {
// The four local periods hold a preference and at most one pending lesson.
// Times, play history and appearance data do not belong in this record.
struct LivingHabit {
    struct Lesson {
        int learned = 0, pending = 0;
        bool operator==(const Lesson &) const = default;
    };
    unsigned favorite = 0;
    int routine = SCLiveAdaptive;
    std::array<Lesson, 4> periods{};
    bool operator==(const LivingHabit &) const = default;
    static int localHour() {
        SYSTEMTIME local{};
        GetLocalTime(&local);
        return local.wHour;
    }
    static int period(int hour) {
        if (hour < 0 || hour > 23) return -1;
        return hour < 5 || hour >= 22 ? 3 : hour < 11 ? 0 : hour < 17 ? 1 : 2;
    }
    static int category(int event) {
        switch (event) {
        case SCLiveChase: case SCLiveWrestle: case SCLiveCuddle: case SCLiveGroom:
        case SCLiveSteal: case SCLiveSleepTogether: case SCLiveCompete: case SCLiveTag:
        case SCLiveHighFive: case SCLiveLeapfrog: case SCLiveDuet: case SCLiveBoop:
            return SCLiveSocial;
        case SCLiveBed: case SCLiveBoxNap: case SCLiveEat: case SCLivePet:
            return SCLiveCozy;
        case SCLiveLift: case SCLiveToss: case SCLiveJump: case SCLiveFall: case SCLiveStartle:
        case SCLiveMimic: case SCLiveZoomies: case SCLiveKnock: case SCLiveDizzy:
        case SCLiveClimb: case SCLiveSlide:
        case SCLiveLedgePeek: case SCLiveBalance: case SCLivePounce: case SCLiveOrbit:
        case SCLiveScratch: case SCLiveTunnel: case SCLiveToy:
            return SCLivePlayful;
        default: return 0;
        }
    }
    bool valid() const {
        if (routine < SCLiveAdaptive || routine > SCLiveClassic || favorite > 0x7fffffff) return false;
        return std::all_of(periods.begin(),periods.end(),[](const Lesson &p) {
            return p.learned>=0 && p.learned<=SCLiveSocial && p.pending>=0 && p.pending<=SCLiveSocial &&
                   (!p.pending || p.pending!=p.learned);
        });
    }
    bool practiced() const {
        return std::any_of(periods.begin(),periods.end(),[](const Lesson &p){return p.pending || p.learned;});
    }
    int mode(int hour) const {
        const int slot=period(hour);
        return routine==SCLiveAdaptive && slot>=0 ? periods[slot].learned : routine;
    }
    bool practice(int event, int hour) {
        const int slot=period(hour), style=category(event);
        if (slot<0 || !style || routine!=SCLiveAdaptive) return false;
        auto &lesson=periods[slot];
        const auto old=lesson;
        if (style==lesson.pending) lesson={style,0};
        else lesson.pending=style==lesson.learned ? 0 : style;
        return old!=lesson;
    }
};
} // namespace win
