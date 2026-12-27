#pragma once
#include "ScreenSurvey.hpp"
namespace win {
// Scoped to the survey thread. A read-only playback-state query. Unsupported
// sessions and ambiguous matches stay unknown and the screen stays covered.
class NowPlaying {
  public:
    NowPlaying();
    ~NowPlaying();
    void sample(vector<VideoGuard::Reading> &);

  private:
    friend struct PlaybackChecks;
    struct Reader;
    std::unique_ptr<Reader> reader;
    bool initialized = false;
};
} // namespace win
