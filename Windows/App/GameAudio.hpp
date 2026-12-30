#pragma once
#include "GameRhythm.hpp"

namespace win {
// A worker owns all WASAPI handles and publishes beat estimates, never PCM.
// A preview panel must renew its short, explicitly enabled test each draw.
class GameAudio {
    struct State;
    std::shared_ptr<State> state;
    HANDLE worker = nullptr;

  public:
    GameAudio() = default;
    ~GameAudio();
    GameAudio(const GameAudio &) = delete;
    GameAudio &operator=(const GameAudio &) = delete;
    void follow(const Program &, const GameTempo *, bool panel = false,
                const MusicPlayer *player = nullptr,
                const std::map<wstring, wstring> *excluded = nullptr);
    bool tracking() const;
    bool player() const;
    SCBeat read(double time) const;
};
} // namespace win
