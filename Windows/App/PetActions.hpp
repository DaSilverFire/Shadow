#pragma once
#include "Base.hpp"
#include <optional>
#include <string_view>

namespace win {
struct PoseLane {
    const char *key;
    const wchar_t *label;
};
inline constexpr PoseLane lanes[] = {{"nod", L"Nod"},           {"tilt", L"Tilt"},
                                     {"look", L"Turn head"},    {"earL", L"Left ear"},
                                     {"earR", L"Right ear"},    {"blink", L"Close eyes"},
                                     {"jaw", L"Open mouth"},    {"gazeX", L"Look across"},
                                     {"gazeY", L"Look up"},     {"tail", L"Swing"},
                                     {"curl", L"Curl tip"},     {"raise", L"Lift tail"},
                                     {"pawL", L"Left paw"},     {"pawR", L"Right paw"},
                                     {"reachL", L"Reach left"}, {"reachR", L"Reach right"},
                                     {"footL", L"Left foot"},   {"footR", L"Right foot"},
                                     {"bow", L"Bow"},           {"sway", L"Sway"},
                                     {"rise", L"Stand tall"},   {"hop", L"Jump"},
                                     {"twist", L"Twist"},       {"roll", L"Roll"},
                                     {"pitch", L"Pitch"},       {"squash", L"Squash"}};
static_assert(std::size(lanes) == SCMotionChannelCount);
int matchedClip(const std::string &);
struct PetKey {
    double at = 0;
    // Retain explicit zeros and omitted curves across an unedited round trip.
    std::array<double, SCMotionChannelCount> value{};
    uint32_t present = 0;
    int curve = -1;
    bool operator==(const PetKey &) const = default;
    void set(int lane, double v, bool explicitZero = false);
    static PetKey sample(const vector<PetKey> &, double);
};
struct PetAction {
    wstring name;
    int clip = -1; // unassigned takes are stored, never played on the desktop
    vector<PetKey> frames;
    std::optional<double> strength;
    bool operator==(const PetAction &) const = default;
};
using ActionList = vector<PetAction>;
using Animations = std::shared_ptr<const ActionList>;
inline bool sameActions(const Animations &a, const Animations &b) {
    return a == b || (a && b && *a == *b);
}
Animations checkedActions(ActionList);
Animations decodeActions(std::string_view);
std::string encodeActions(const Animations &);
std::shared_ptr<SCModel> animate(const SCModel *source, const Animations &);

struct PoseBook {
    ActionList takes;
    int slot = SCIdle;
    double phase = .42;
    bool operator==(const PoseBook &) const = default;
    int index() const;
    int selected() const;
    PetKey sample() const;
    void edit(const std::function<void(PetKey &)> &);
    void add();
    void removeKey();
    void use(int position);
    void append(const ActionList &);
    static const ActionList &examples();
    void example(int i);
};
namespace exchange {
Animations readClips(const wstring &path);
Animations glbClips(const std::string &bytes);
} // namespace exchange
} // namespace win
