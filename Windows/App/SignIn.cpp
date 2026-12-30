#include "SignIn.hpp"
#include "Base.hpp"
#include "../Setup/UserLinks.hpp"

namespace win::signin {
namespace {
const shadowSetup::UserLinks &mine() {
#ifdef SHADOW_ROOM_PREVIEW
    static const auto links = shadowSetup::UserLinks::current(L"Shadow Playroom Preview", L"Shadow Playroom Preview.exe");
#else
    static const auto links = shadowSetup::UserLinks::current(L"Shadow", L"Shadow.exe");
#endif
    return links;
}
bool installed() {
    return shadowSetup::same(thisFile(), mine().program) && shadowSetup::plain(mine().program, false);
}
double last = -1;
State status = State::Portable;
}
State state() {
    if (!installed()) return State::Portable;
    const double t = now();
    if (last < 0 || t - last >= 1) {
        last = t;
        const auto setting = mine().status();
        using S = shadowSetup::UserLinks::Status;
        status = setting == S::Owned ? State::On : setting == S::Missing ? State::Off : State::Conflict;
    }
    return status;
}
bool set(bool enabled) {
    last = -1;
    return installed() && mine().setLogin(enabled);
}
} // namespace win::signin
