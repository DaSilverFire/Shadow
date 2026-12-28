#include "PetActions.hpp"
#include "PetFiles.hpp"
#include "PetJson.hpp"
#include <set>
#include <filesystem>

namespace win {
namespace {
constexpr const char *curves[]{"smooth", "linear", "hold"};
constexpr char bad[] =
    "Use a named animation with ordered poses from 0 to 1, known channels and one take per action.";
constexpr char many[] = "Use at most 64 takes, 181 poses per take and 4,096 poses in a design.";
int slotID(const std::string &id) {
    for (int i = 0; i < SCClipCount; ++i)
        if (id == sc_clip(i).key)
            return i;
    return -1;
}
bool validName(const wstring &name) {
    return !name.empty() && narrow(name).size() <= 192 &&
           std::any_of(name.begin(), name.end(), [](wchar_t c) { return !std::iswspace(c); }) &&
           std::none_of(name.begin(), name.end(),
                        [](wchar_t c) { return c < 32 || (c >= 127 && c < 160); });
}
} // namespace

int matchedClip(const std::string &label) {
    const auto lettersOnly = [](std::string s) {
        std::erase_if(s, [](unsigned char c) { return !std::isalpha(c); });
        for (char &c : s)
            c = char(std::tolower((unsigned char)c));
        return s;
    };
    auto key = lettersOnly(label);
    int exact = slotID(key);
    if (exact >= 0)
        return exact;
    for (int i = 0; i < SCClipCount; ++i)
        if (key == lettersOnly(sc_clip(i).title))
            return i;
    static const std::map<std::string, int> synonyms{
        {"standing", SCIdle},  {"stand", SCIdle},       {"idleloop", SCIdle},    {"breathe", SCIdle},
        {"walking", SCWalk},   {"walkcycle", SCWalk},   {"walkloop", SCWalk},    {"running", SCRun},
        {"sprint", SCRun},     {"runloop", SCRun},      {"gallop", SCRun},       {"sitting", SCSit},
        {"sleeping", SCSleep}, {"asleep", SCSleep},     {"nap", SCSleep},        {"bark", SCMeow},
        {"squeak", SCMeow},    {"howl", SCMeow},        {"call", SCMeow},        {"speak", SCMeow},
        {"voice", SCMeow},     {"petted", SCPurr},      {"petting", SCPurr},     {"cuddle", SCPurr},
        {"nuzzle", SCPurr},    {"jump", SCLeap},        {"hop", SCLeap},         {"leftclick", SCLeft},
        {"pawleft", SCLeft},   {"rightclick", SCRight}, {"pawright", SCRight},   {"middleclick", SCBoth},
        {"paws", SCBoth},      {"wag", SCTailChase},    {"tailwag", SCTailChase}};
    auto found = synonyms.find(key);
    return found == synonyms.end() ? -1 : found->second;
}
Animations checkedActions(ActionList list) {
    using exchange::require;
    if (list.empty())
        return {};
    require(list.size() <= 64, many);
    size_t total = 0;
    std::set<int> assigned;
    for (const auto &a : list) {
        total += a.frames.size();
        require(total <= 4096 && a.frames.size() <= 181, many);
        require(validName(a.name) && a.clip >= -1 && a.clip < SCClipCount &&
                    (a.clip < 0 || assigned.insert(a.clip).second),
                bad);
        const double amount = a.strength.value_or(1.);
        require(amount >= 0 && amount <= 1 && a.frames.size() >= 2 && a.frames.front().at == 0. &&
                    a.frames.back().at == 1.,
                bad);
        float prior = -1;
        for (const auto &key : a.frames) {
            require(key.at >= 0 && key.at <= 1 && float(key.at) - prior >= .0001f && key.curve >= -1 &&
                        key.curve <= 2,
                    bad);
            for (auto v : key.value)
                require(v >= -1 && v <= 1, bad);
            prior = float(key.at);
        }
    }
    return std::make_shared<const ActionList>(std::move(list));
}
Animations decodeActions(std::string_view text) {
    using namespace exchange;
    const auto data = parse(text);
    require(data.is_array() && data.size() <= 64, many);
    ActionList actions;
    size_t total = 0;
    try {
        for (auto &item : data) {
            PetAction a;
            a.name = wide(word(item.at("name"), 192).c_str());
            if (has(item, "slot")) {
                a.clip = slotID(word(item.at("slot")));
                require(a.clip >= 0, bad);
            }
            if (has(item, "strength"))
                a.strength = numberOf(item.at("strength"));
            const auto &frames = list(item, "frames");
            total += frames.size();
            require(total <= 4096 && frames.size() <= 181, many);
            for (const auto &key : frames) {
                PetKey pose{numberOf(key.at("at"))};
                const auto &values = key.at("values");
                require(values.is_object(), bad);
                for (auto &[name, v] : values.items()) {
                    auto hit = std::find_if(std::begin(lanes), std::end(lanes),
                                            [&](auto &l) { return name == l.key; });
                    require(hit != std::end(lanes), bad);
                    pose.set(int(hit - lanes), numberOf(v), true);
                }
                if (has(key, "curve")) {
                    const auto value = word(key.at("curve"));
                    auto it = std::find(std::begin(curves), std::end(curves), value);
                    require(it != std::end(curves), bad);
                    pose.curve = int(it - curves);
                }
                a.frames.push_back(pose);
            }
            actions.push_back(std::move(a));
        }
    } catch (const Json::exception &) {
        throw std::runtime_error(bad);
    }
    return checkedActions(std::move(actions));
}
std::string encodeActions(const Animations &actions) {
    using exchange::Json;
    Json result = Json::array();
    if (actions)
        for (const auto &a : *actions) {
            Json item{{"name", narrow(a.name)}, {"frames", Json::array()}};
            if (a.clip >= 0)
                item["slot"] = sc_clip(a.clip).key;
            if (a.strength)
                item["strength"] = *a.strength;
            for (const auto &pose : a.frames) {
                Json row{{"at", pose.at}, {"values", Json::object()}};
                for (size_t i = 0; i < std::size(lanes); ++i)
                    if (pose.present & (1u << i))
                        row["values"][lanes[i].key] = pose.value[i];
                if (pose.curve >= 0)
                    row["curve"] = curves[pose.curve];
                item["frames"].push_back(std::move(row));
            }
            result.push_back(std::move(item));
        }
    return result.dump();
}
std::shared_ptr<SCModel> animate(const SCModel *source, const Animations &actions) {
    vector<SCMotionKey> keys;
    if (actions)
        for (const auto &a : *actions) {
            if (a.clip < 0)
                continue;
            for (const auto &p : a.frames) {
                SCMotionKey k{a.clip, std::max(0, p.curve), float(p.at)};
                for (size_t i = 0; i < std::size(lanes); ++i)
                    k.channel[i] = float(p.value[i] * a.strength.value_or(1.));
                keys.push_back(k);
            }
        }
    if (keys.empty())
        return {};
    std::shared_ptr<SCModel> result(sc_motion_actor(source, keys.data(), int32_t(keys.size())),
                                    sc_model_close);
    exchange::require(bool(result), bad);
    return result;
}
void PetKey::set(int lane, double v, bool explicitZero) {
    exchange::require(lane >= 0 && lane < SCMotionChannelCount && v >= -1 && v <= 1, bad);
    if (!explicitZero && std::abs(v) < .00001) {
        value[lane] = 0;
        present &= ~(1u << lane);
    } else {
        value[lane] = v;
        present |= 1u << lane;
    }
}
PetKey PetKey::sample(const vector<PetKey> &rows, double t) {
    PetKey result{t};
    auto found =
        std::lower_bound(rows.begin(), rows.end(), t, [](const auto &k, double p) { return k.at < p; });
    if (found != rows.end() && found->at == t)
        return *found;
    if (found == rows.begin() || found == rows.end())
        return result;
    const auto b = size_t(found - rows.begin()), a = b - 1;
    const auto width = rows[b].at - rows[a].at, u = (t - rows[a].at) / width;
    result.curve = rows[a].curve;
    for (int lane = 0; lane < SCMotionChannelCount; lane++) {
        const auto slope = [&](size_t i) {
            return (rows[i].value[lane] - rows[i - 1].value[lane]) / (rows[i].at - rows[i - 1].at);
        };
        const auto tangent = [&](size_t i) {
            if (!i || i + 1 == rows.size() || rows[i - 1].curve == 2 || rows[i].curve == 2)
                return 0.;
            const double l = slope(i), r = slope(i + 1);
            return l * r <= 0 ? 0. : width * 2 * l * r / (l + r);
        };
        const double v = rows[a].value[lane], w = rows[b].value[lane];
        const double next = result.curve == 2 ? v
                            : result.curve == 1
                                ? v + u * (w - v)
                                : v + (w - v) * u * u * (3 - 2 * u) +
                                      u * (1 - u) * (tangent(a) * (1 - u) - tangent(b) * u);
        result.set(lane, std::clamp(next, -1., 1.));
    }
    return result;
}
int PoseBook::index() const {
    for (int i = 0; i < int(takes.size()); ++i)
        if (takes[i].clip == slot)
            return i;
    return -1;
}
int PoseBook::selected() const {
    const int n = index();
    if (n >= 0)
        for (int i = 0; i < int(takes[n].frames.size()); ++i)
            if (std::abs(takes[n].frames[i].at - phase) < .00018)
                return i;
    return -1;
}
PetKey PoseBook::sample() const {
    const int n = index(), i = selected();
    if (n < 0)
        return PetKey{phase};
    return i >= 0 ? takes[n].frames[i] : PetKey::sample(takes[n].frames, phase);
}
void PoseBook::edit(const std::function<void(PetKey &)> &change) {
    if (index() < 0)
        takes.push_back({wide(sc_clip(slot).title), slot, {{0}, {1}}});
    auto &frames = takes[index()].frames;
    if (int i = selected(); i >= 0) {
        phase = frames[i].at;
        change(frames[i]);
        return;
    }
    auto k = sample();
    change(k);
    const auto at =
        std::find_if(frames.begin(), frames.end(), [&](const auto &v) { return v.at > phase; });
    frames.insert(at, k);
}
void PoseBook::add() {
    if (int i = selected(); i >= 0) {
        auto &frames = takes[index()].frames;
        const size_t j = std::min<size_t>(i, frames.size() - 2);
        phase = .5 * (frames[j].at + frames[j + 1].at);
    }
    edit([](auto &) {});
}
void PoseBook::removeKey() {
    const int i = selected();
    if (i <= 0)
        return;
    auto &frames = takes[index()].frames;
    if (i + 1 < int(frames.size())) {
        frames.erase(frames.begin() + i);
        phase = frames[i - 1].at;
    }
}
void PoseBook::use(int position) {
    if (int n = index(); n >= 0)
        takes[n].clip = -1;
    if (position < 0 || position >= int(takes.size()))
        return;
    auto &a = takes[position];
    a.clip = slot;
    phase = .5;
    for (const auto &k : a.frames)
        if (k.at > 0 && k.at < 1 && k.present) {
            phase = k.at;
            break;
        }
}
void PoseBook::append(const ActionList &incoming) {
    if (incoming.empty())
        return;
    std::set<int> used;
    for (const auto &a : takes)
        used.insert(a.clip);
    int next = -1;
    const auto first = takes.size();
    for (auto a : incoming) {
        if (a.clip >= 0 && !used.insert(a.clip).second)
            a.clip = -1;
        if (a.clip >= 0 && next < 0)
            next = a.clip;
        takes.push_back(std::move(a));
    }
    if (next >= 0)
        slot = next;
    else if (index() < 0)
        takes[first].clip = slot;
    phase = .42;
}
void PoseBook::example(int i) {
    if (i < 0 || i >= int(examples().size()))
        return;
    if (int n = index(); n >= 0)
        takes[n].clip = -1;
    takes.push_back(examples()[i]);
    takes.back().clip = slot;
    phase = takes.back().frames[2].at;
}

Animations exchange::readClips(const wstring &path) {
    const auto data = readBytes(path);
    auto ext = std::filesystem::path(path).extension().wstring();
    CharLowerBuffW(ext.data(), DWORD(ext.size()));
    Animations actions;
    if (ext == L".glb")
        actions = glbClips(data);
    else {
        const auto j = parse(data);
        require(ext == L".shadowpet" && j.value("format", "") == "shadow.pet" &&
                    integer(j.at("version")) == 1,
                format);
        if (has(j, "animations"))
            actions = decodeActions(j.at("animations").dump());
    }
    require(bool(actions), "There are no usable animation clips in this file.");
    return actions;
}
// Keep the six starting poses identical to the Mac editor's PoseBook.
const ActionList &PoseBook::examples() {
    static const auto book = decodeActions(R"poses([
{"name":"Curious ears","frames":[{"at":0.0,"values":{}},{"at":0.17,"values":{"tilt":0.18,"look":0.2}},{"at":0.27,"values":{"tilt":0.36,"earL":0.96,"earR":-0.22,"gazeX":0.32}},{"at":0.32,"values":{"tilt":0.31,"earL":-0.14,"earR":0.42}},{"at":0.42,"values":{"tilt":0.3,"earL":0.31,"earR":0.79}},{"at":0.51,"values":{"tilt":0.14,"blink":0.94,"nod":0.16}},{"at":0.61,"values":{"nod":-0.05}},{"at":0.82,"values":{}},{"at":1.0,"values":{}}]},
{"name":"Little wave","frames":[{"at":0.0,"values":{}},{"at":0.13,"values":{"sway":-0.42,"squash":0.42}},{"at":0.29,"values":{"pawL":0.92,"reachL":0.54,"tilt":-0.41,"sway":-0.52,"rise":0.22}},{"at":0.4,"values":{"pawL":0.64,"reachL":0.1,"tilt":-0.3,"sway":-0.5,"blink":0.45}},{"at":0.51,"values":{"pawL":1.0,"reachL":0.66,"tilt":-0.46,"sway":-0.5,"jaw":0.21}},{"at":0.68,"values":{"pawL":0.26,"tilt":-0.13,"sway":-0.33}},{"at":0.76,"values":{"bow":0.21}},{"at":0.94,"values":{}},{"at":1.0,"values":{}}]},
{"name":"Double bounce","frames":[{"at":0.0,"values":{}},{"at":0.14,"values":{"squash":0.77,"bow":0.46}},{"at":0.29,"values":{"hop":0.92,"rise":0.47,"pawL":0.21,"pawR":0.38,"tail":0.43,"squash":-0.26}},{"at":0.44,"values":{"squash":0.73,"bow":0.37,"blink":0.65}},{"at":0.57,"values":{"hop":0.6,"rise":0.29,"pawL":0.25,"pawR":0.1,"tail":-0.33}},{"at":0.7,"values":{"squash":0.48,"bow":0.34}},{"at":0.83,"values":{"rise":0.17}},{"at":1.0,"values":{}}]},
{"name":"Take a bow","frames":[{"at":0.0,"values":{}},{"at":0.18,"values":{"rise":0.57,"raise":0.37,"nod":-0.26}},{"at":0.44,"values":{"bow":0.94,"nod":0.46,"blink":1.0,"raise":0.29,"squash":0.42}},{"at":0.6,"values":{"bow":0.83,"nod":0.38,"blink":0.92,"raise":0.16}},{"at":0.84,"values":{"rise":0.16,"nod":-0.15}},{"at":1.0,"values":{}}]},
{"name":"Tail swish","frames":[{"at":0.0,"values":{}},{"at":0.2,"values":{"tail":0.8,"curl":0.18,"sway":-0.28}},{"at":0.43,"values":{"tail":-0.81,"raise":0.25,"sway":0.23,"earR":0.33}},{"at":0.65,"values":{"tail":0.55,"raise":0.15,"sway":-0.18}},{"at":0.86,"values":{"tail":-0.27,"sway":0.08}},{"at":1.0,"values":{}}]},
{"name":"What’s that?","frames":[{"at":0.0,"values":{}},{"at":0.1,"values":{"blink":0.8,"squash":0.28}},{"at":0.21,"values":{"tilt":0.53,"look":-0.56,"gazeX":-0.4,"earR":-0.42,"rise":0.52}},{"at":0.44,"values":{"tilt":0.39,"look":-0.41,"gazeX":0.23,"earR":0.43}},{"at":0.61,"values":{"tilt":-0.4,"look":0.31,"earL":0.47}},{"at":0.8,"values":{"tilt":-0.17}},{"at":1.0,"values":{}}]}
])poses");
    return *book;
}
} // namespace win
