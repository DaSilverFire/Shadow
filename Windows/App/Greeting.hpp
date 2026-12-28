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
inline vector<wstring> greetings(SCSpecies family) {
    if (family == SCSpeciesFox)
        return {L"Surprise", L"Brush wave", L"Pounce twice", L"Cheek press", L"Snow dig", L"Sneeze", L"Firefly leap", L"Nose kiss", L"Turn and yip"};
    if (family == SCSpeciesRabbit)
        return {L"Surprise", L"Paw hello", L"Binky hop", L"Ear cuddle", L"Burrow", L"Sniffle", L"Butterfly tap", L"Bunny kiss", L"Ear salute"};
    if (family == SCSpeciesRedPanda)
        return {L"Surprise", L"Paw fan", L"Branch hop", L"Brush cuddle", L"Leaf pat", L"Achoo", L"Paws up", L"Cheek kiss", L"Tail parade"};
    if (family == SCSpeciesRaccoon)
        return {L"Surprise", L"Finger wave", L"Skitter", L"Nose rub", L"Treasure hunt", L"Dust sneeze", L"Star grab", L"Send a kiss", L"Lookout"};
    if (family == SCSpeciesOtter)
        return {L"Surprise", L"Paddle wave", L"River leap", L"Cheek pats", L"Paddle", L"Sneeze", L"Pebble catch", L"Nose kiss", L"Float pose"};
    if (family == SCSpeciesFerret)
        return {L"Surprise", L"Paw hello", L"Side hop", L"Head rub", L"Dig", L"Snuffle", L"Quick grab", L"Whisker kiss", L"Lookout"};
    const bool dog = family == SCSpeciesDog;
    return {L"Surprise", L"Wave", L"Hop", dog ? L"Tilt" : L"Nuzzle", dog ? L"Bow" : L"Pounce",
            L"Sneeze", dog ? L"Air catch" : L"Flycatcher", dog ? L"Kisses" : L"Kiss", dog ? L"Howl" : L"Arch"};
}
} // namespace win
