#pragma once
#include "Base.hpp"

namespace win {
// The first six values already belong to saved 3.4 profiles. Run only makes sense at a screen edge.
enum class Greeting { Surprise, Wave, Hop, Nuzzle, Play, Run, Sneeze, Catch, Kiss, Show };
inline constexpr Greeting welcome[] = {Greeting::Surprise, Greeting::Wave, Greeting::Hop, Greeting::Nuzzle, Greeting::Play,
                                       Greeting::Sneeze, Greeting::Catch, Greeting::Kiss, Greeting::Show};
inline constexpr int surprises[] = {SCFlourishWave, SCFlourishKiss, SCFlourishCatch, SCFlourishSnuggle,
                                    SCFlourishShow, SCFlourishHop, SCFlourishSneeze, SCFlourishPlay};
inline int reaction(Greeting choice, int turn) {
    switch (choice) {
    case Greeting::Wave: return SCFlourishWave;
    case Greeting::Hop: return SCFlourishHop;
    case Greeting::Nuzzle: return SCFlourishSnuggle;
    case Greeting::Play: return SCFlourishPlay;
    case Greeting::Run: return 0;
    case Greeting::Sneeze: return SCFlourishSneeze;
    case Greeting::Catch: return SCFlourishCatch;
    case Greeting::Kiss: return SCFlourishKiss;
    case Greeting::Show: return SCFlourishShow;
    default: return surprises[size_t(std::max(0, turn)) % std::size(surprises)];
    }
}
inline vector<wstring> greetings(bool dog) {
    return {L"Surprise", L"Wave", L"Hop", dog ? L"Tilt" : L"Nuzzle", dog ? L"Bow" : L"Pounce",
            L"Sneeze", dog ? L"Air catch" : L"Flycatcher", dog ? L"Kisses" : L"Kiss", dog ? L"Howl" : L"Arch"};
}
} // namespace win
