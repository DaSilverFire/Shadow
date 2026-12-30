#pragma once
#include "LivingSafety.hpp"
#include <memory>

namespace win {
struct Prefs;
// Only the standalone preview creates this service. Construction never
// touches global input or creates a desktop window. Opt-in lasts one launch.
class LivingHost {
  public:
    LivingHost();
    ~LivingHost();
    LivingHost(const LivingHost &) = delete;
    void toggle(const Prefs &);
    void changed(const Prefs &);
    void suspend(bool);
    bool enabled() const;
    bool ownsKeys() const;
    LiveHold status() const;
    const wchar_t *description() const;

  private:
    struct Worker;
    std::unique_ptr<Worker> worker;
};
} // namespace win
