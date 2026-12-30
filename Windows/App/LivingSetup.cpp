#include "LivingSetup.hpp"
#include "Prefs.hpp"
#include "PetJson.hpp"
#include "LivingGuestStore.hpp"
#include <chrono>
#include <set>

namespace win {
namespace {
constexpr auto valueName = L"LivingDesktop.v1";
constexpr size_t limit = 512 * 1024;
constexpr size_t maxHabits = 2048;
constexpr int awaySeconds = 15 * 60;
int64_t wallTime() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}
double phase(const LivingVisit &v, double t) {
    const auto duration = v.minutes * 60.;
    return std::fmod(std::max(0., t - v.until + duration), duration + awaySeconds);
}
bool validId(const wstring &s) {
    if (s.empty() || s.size() > 96)
        return false;
    return std::all_of(s.begin(), s.end(), [](wchar_t c) {
        return c == '-' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
}
} // namespace

bool LivingVisit::active(double t) const {
    if (id.empty() || (!token.empty() && !pet))
        return false;
    return repeats() ? phase(*this, t) < minutes * 60. : t < until;
}
double LivingVisit::remaining(double t) const {
    if (id.empty())
        return 0;
    if (!repeats())
        return std::clamp(until - t, 0., minutes * 60.);
    const double left = minutes * 60. - phase(*this, t);
    return left > 0 ? left : left + awaySeconds;
}

bool LivingSetup::validDuration(int n) {
    return std::find(std::begin(durations), std::end(durations), n) != std::end(durations);
}
wstring LivingSetup::occupant(int index, double t) const {
    if (index < 0 || index >= extra)
        return {};
    return visitors[index].active(t) ? visitors[index].id : residents[index];
}
int LivingSetup::personality(const wstring &id) const {
    for (const auto &guest : visitors)
        if ((guest.pet || !guest.token.empty()) && guest.id == id)
            return guest.temperament;
    const auto found = temperaments.find(id);
    return found == temperaments.end() ? SCLiveNatural : found->second;
}
bool LivingSetup::personality(const wstring &id, int value) {
    if (value < SCLiveNatural || value > SCLiveCurious || !validId(id))
        return false;
    for (auto &guest : visitors)
        if (guest.pet && guest.id == id) {
            guest.temperament = value;
            return true;
        }
    if (value == SCLiveNatural)
        temperaments.erase(id);
    else if (temperaments.size() < 320 || temperaments.contains(id))
        temperaments[id] = value;
    else
        return false;
    return true;
}
LivingHabit LivingSetup::habit(const wstring &id) const {
    if (id.empty()) return {};
    for (const auto &v:visitors)
        if (v.id==id && (v.pet || !v.token.empty())) return v.habit;
    const auto it=habits.find(id);
    return it==habits.end() ? LivingHabit{} : it->second;
}
const LivingPiece *LivingSetup::piece(unsigned key) const {
    if (key)
        for (const auto &p:furniture)
            if (p.key==key) return &p;
    return nullptr;
}
bool LivingSetup::setHabit(const wstring &id, LivingHabit value) {
    if (!validId(id) || !value.valid()) return false;
    if (!piece(value.favorite)) value.favorite=0;
    for (auto &v:visitors)
        if (v.id==id && (v.pet || !v.token.empty())) {
            v.habit=value;
            return true;
        }
    if (id.starts_with(L"guest-")) return false;
    if (value==LivingHabit{}) habits.erase(id);
    else if (habits.size()<maxHabits || habits.contains(id)) habits[id]=value;
    else return false;
    return true;
}
bool LivingSetup::removeSpot(unsigned key) {
    if (!key || !std::erase_if(furniture,[&](const auto &p){return p.key==key;})) return false;
    for (auto &[id,value]:habits)
        if (value.favorite==key) value.favorite=0;
    std::erase_if(habits,[](const auto &row){return row.second==LivingHabit{};});
    for (auto &v:visitors)
        if (v.habit.favorite==key) v.habit.favorite=0;
    return true;
}
bool LivingSetup::invite(const Prefs &p, int index, const wstring &id, int minutes, double t) {
    if (index < 0 || index >= extra || !validDuration(minutes) || !std::isfinite(t) || !validId(id) ||
        id == p.cat || !p.available(id) || visitors[index].repeats())
        return false;
    for (int i = 0; i < extra; ++i)
        if (i != index && (residents[i] == id || visitors[i].id == id))
            return false;
    visitors[index] = {};
    if (minutes)
        visitors[index] = {id, p.called(id), {}, t + minutes * 60., SCLiveNatural, minutes};
    else
        residents[index] = id;
    return true;
}
bool LivingSetup::guest(int index, CatRef pet, wstring name, int minutes, double t) {
    if (index < 0 || index >= extra || !pet || !validDuration(minutes) || minutes <= 0 ||
        !std::isfinite(t) || visitors[index].repeats())
        return false;
    if (name.empty())
        name = pet->name;
    visitors[index] = {L"guest-" + std::to_wstring(Cat::another()),
                       std::move(name),
                       std::move(pet),
                       t + minutes * 60.,
                       SCLiveNatural,
                       minutes};
    return true;
}
bool LivingSetup::schedule(int index, int minutes, bool returns, double t, const wstring &directory,
                           int64_t wall) {
    if (index < 0 || index >= extra || !validDuration(minutes) || !minutes || !std::isfinite(t))
        return false;
    auto &v = visitors[index];
    if (v.id.empty() || (!v.token.empty() && !v.pet))
        return false;
    if (!wall)
        wall = wallTime();
    if (wall < 1)
        return false;
    if (returns && v.pet && v.token.empty()) {
        if (!v.recipe)
            return false;
        try {
            v.token = LivingGuestStore::keep(*v.recipe, directory);
        } catch (const std::exception &) {
            return false;
        }
    } else if (!returns && !v.token.empty()) {
        if (!LivingGuestStore::remove(v.token, directory))
            return false;
        v.token.clear();
    }
    v.since = returns ? wall : 0;
    v.minutes = minutes;
    v.until = t + minutes * 60.;
    return true;
}
void LivingSetup::resume(const Prefs &p, double t, const wstring &directory, int64_t wall) {
    if (!wall)
        wall = wallTime();
    for (auto &v : visitors) {
        if (!v.repeats())
            continue;
        const auto elapsed = std::max<int64_t>(0, wall - v.since) % (v.minutes * 60 + awaySeconds);
        v.until = t + v.minutes * 60. - elapsed;
        if (v.token.empty()) {
            if (v.id == p.cat || !p.available(v.id))
                v = {};
            else
                v.name = p.called(v.id);
            continue;
        }
        try {
            v.recipe = std::make_shared<PetDraft>(LivingGuestStore::open(v.token, directory));
            v.pet = v.recipe->pet;
            v.name = v.recipe->profile.nickname.empty() ? v.pet->name : v.recipe->profile.nickname;
        } catch (const std::exception &) {
            // Leave a missing visit listed so the user can end it. Never
            // substitute the main pet, download a template or follow a path.
            v.recipe.reset();
            v.pet.reset();
            v.name = L"Guest unavailable";
        }
    }
}
bool LivingSetup::expire(double t) {
    bool changed = false;
    for (auto &guest : visitors)
        if (!guest.id.empty() && !guest.repeats() && !guest.active(t)) {
            guest = {};
            changed = true;
        }
    return changed;
}
double LivingSetup::nextExpiry(double t) const {
    double seconds = 3600.;
    for (const auto &v : visitors)
        if (!v.id.empty())
            seconds = std::min(seconds, v.remaining(t));
    return seconds;
}
bool LivingSetup::dismiss(int index, const wstring &directory) {
    if (index < 0 || index >= extra)
        return false;
    const auto &token = visitors[index].token;
    // Forget an invalid receipt without deleting the unverified file.
    const bool removed = token.empty() || LivingGuestStore::remove(token, directory);
    if (!visitors[index].id.empty())
        visitors[index] = {};
    else
        residents[index].clear();
    return removed;
}
void LivingSetup::remove(const wstring &id) {
    habits.erase(id);
    temperaments.erase(id);
    for (auto &v : visitors)
        if (v.id == id)
            v = {};
    for (auto &resident : residents)
        if (resident == id)
            resident.clear();
}
void LivingSetup::swapPrimary(const wstring &before, const wstring &after) {
    if (before == after)
        return;
    for (int i = 0; i < extra; ++i) {
        if (visitors[i].id == after)
            visitors[i] = {};
        if (residents[i] == after)
            residents[i] = before;
    }
}
bool LivingSetup::needs(const Prefs &p, const wstring &body, double t) const {
    for (int i = 0; i < extra; ++i) {
        if (!residents[i].empty() && p.base(residents[i]) == body)
            return true;
        const auto &v = visitors[i];
        if ((v.repeats() || v.active(t)) && (v.pet ? v.pet->name : p.base(v.id)) == body)
            return true;
    }
    return false;
}
int LivingSetup::place(int kind, int screen, double x, double y) {
    if (furniture.size() >= SCLivePropLimit)
        return -1;
    do {
        serial = (serial % 0x7fffffff) + 1;
    } while (
        std::any_of(furniture.begin(), furniture.end(), [&](const auto &p) { return p.key == serial; }));
    LivingPiece p{serial, kind, screen, x, y};
    if (!p.valid())
        return -1;
    furniture.push_back(p);
    return int(furniture.size() - 1);
}

vector<uint8_t> LivingSetup::encode() const {
    using exchange::Json;
    Json doc{{"format", 1},
             {"enabled", enabled},
             {"windows", windows},
             {"events", spontaneous},
             {"pointerPlay", pointerPlay},
             {"button", button},
             {"members", Json::array()},
             {"personalities", Json::object()},
             {"items", Json::array()}};
    for (const auto &id : residents)
        doc["members"].push_back(narrow(id));
    for (int i = 0; i < extra; ++i) {
        const auto &v = visitors[i];
        if (v.repeats())
            doc["returns"].push_back(
                Json::array({i, v.minutes, v.since, v.temperament,
                             v.token.empty() ? narrow(v.id) : std::string{}, narrow(v.token)}));
    }
    for (const auto &[id, value] : temperaments)
        doc["personalities"][narrow(id)] = value;
    for (const auto &v : furniture)
        doc["items"].push_back(
            Json::array({v.key, v.kind, v.display, v.u, v.v, v.size, v.tint, v.perch}));
    const auto remember=[&](const wstring &id, LivingHabit value) {
        if (!piece(value.favorite)) value.favorite=0;
        if (value==LivingHabit{}) return;
        Json periods=Json::array();
        for (const auto &lesson:value.periods)
            periods.push_back(Json::array({lesson.learned,lesson.pending}));
        doc["habits"][narrow(id)]={{"favorite",value.favorite},{"routine",value.routine},
                                    {"periods",std::move(periods)}};
    };
    for (const auto &[id,value]:habits) remember(id,value);
    // One-time imported visitors leave no durable identity. Returning ones
    // use their private invitation token, even on the first save.
    for (const auto &v:visitors)
        if (v.repeats() && !v.token.empty()) remember(L"guest-"+v.token,v.habit);
    const auto bytes = doc.dump();
    return {bytes.begin(), bytes.end()};
}
std::optional<LivingSetup> LivingSetup::decode(const vector<uint8_t> &bytes) {
    if (bytes.empty() || bytes.size() > limit)
        return {};
    try {
        const auto doc = exchange::parse({reinterpret_cast<const char *>(bytes.data()), bytes.size()});
        using exchange::Json;
        const auto integer = [](const Json &v, int low, int high) {
            exchange::require(v.is_number_integer() && v >= low && v <= high,
                              "Invalid Living Desktop preference.");
            return v.get<int>();
        };
        const auto boolean = [](const Json &v) { return v.get<bool>(); };
        const auto &members = doc.at("members"), &people = doc.at("personalities"),
                   &things = doc.at("items");
        if (integer(doc.at("format"), 1, 1) != 1 || !members.is_array() || members.size() != extra ||
            !people.is_object() || people.size() > 320 || !things.is_array() ||
            things.size() > SCLivePropLimit)
            return {};
        LivingSetup p;
        p.furniture.clear();
        if (doc.contains("enabled"))
            p.enabled = boolean(doc.at("enabled"));
        p.windows = boolean(doc.at("windows"));
        p.spontaneous = boolean(doc.at("events"));
        p.pointerPlay = boolean(doc.at("pointerPlay"));
        p.button = integer(doc.at("button"), 0, 5);
        for (int i = 0; i < extra; ++i) {
            const auto raw = members.at(i).get<std::string>();
            if (raw.size() > 96 || raw.find('\0') != std::string::npos)
                return {};
            auto id = wide(raw.c_str());
            if (!id.empty() && (!validId(id) || (i && id == p.residents[0])))
                return {};
            p.residents[i] = std::move(id);
        }
        if (doc.contains("returns")) {
            const auto &scheduled = doc.at("returns");
            if (!scheduled.is_array() || scheduled.empty() || scheduled.size() > extra)
                return {};
            std::set<wstring> seen;
            for (const auto &row : scheduled) {
                if (!row.is_array() || row.size() != 6)
                    return {};
                const int i = integer(row.at(0), 0, extra - 1);
                auto &v = p.visitors[i];
                if (v.repeats())
                    return {};
                v.minutes = integer(row.at(1), 1, 60);
                if (!validDuration(v.minutes) || !row.at(2).is_number_integer() || row.at(2) < 1 ||
                    row.at(2) > 253402300799LL)
                    return {};
                v.since = row.at(2).get<int64_t>();
                v.temperament = integer(row.at(3), SCLiveNatural, SCLiveCurious);
                const auto raw = row.at(4).get<std::string>(), token = row.at(5).get<std::string>();
                if (raw.size() > 96 || token.size() > 43 || raw.empty() == token.empty() ||
                    raw.find('\0') != std::string::npos || token.find('\0') != std::string::npos)
                    return {};
                v.token = wide(token.c_str());
                if (!v.token.empty() && !LivingGuestStore::valid(v.token))
                    return {};
                v.id = token.empty() ? wide(raw.c_str()) : L"guest-" + v.token;
                if (!validId(v.id) || v.id == p.residents[1 - i] || !seen.insert(v.id).second)
                    return {};
            }
        }
        for (const auto &[key, item] : people.items())
            if (key.size() > 96 || key.find('\0') != std::string::npos ||
                !p.personality(wide(key.c_str()), integer(item, SCLiveNatural, SCLiveCurious)))
                return {};
        std::set<unsigned> known;
        for (const auto &row : things) {
            if (!row.is_array() || row.size() != 8)
                return {};
            const LivingPiece item{unsigned(integer(row.at(0), 1, 0x7fffffff)),
                                   integer(row.at(1), 1, 6),
                                   integer(row.at(2), 0, SCLiveScreenLimit - 1),
                                   row.at(3).get<double>(),
                                   row.at(4).get<double>(),
                                   integer(row.at(5), 60, 180),
                                   integer(row.at(6), -1, 0xffffff),
                                   boolean(row.at(7))};
            if (!item.valid() || !known.insert(item.key).second)
                return {};
            p.serial = std::max(p.serial, item.key);
            p.furniture.push_back(item);
        }
        if (doc.contains("habits")) {
            const auto &all=doc.at("habits");
            if (!all.is_object() || all.size()>maxHabits+extra) return {};
            for (const auto &[id,row]:all.items()) {
                if (id.size()>96 || id.find('\0')!=std::string::npos || !row.is_object()) return {};
                const auto &periods=row.at("periods");
                if (!periods.is_array() || periods.size()!=4) return {};
                LivingHabit value;
                value.favorite=unsigned(integer(row.at("favorite"),0,0x7fffffff));
                value.routine=integer(row.at("routine"),SCLiveAdaptive,SCLiveClassic);
                for (size_t i=0;i<value.periods.size();++i) {
                    const auto &pair=periods[i];
                    if (!pair.is_array() || pair.size()!=2) return {};
                    value.periods[i]={integer(pair[0],0,SCLiveSocial),integer(pair[1],0,SCLiveSocial)};
                }
                if (!p.setHabit(wide(id.c_str()),value)) return {};
            }
        }
        return p;
    } catch (const std::exception &) {
        return {};
    }
}
void LivingSetup::load(HKEY root) {
    DWORD count = 0;
    if (RegGetValueW(root, nullptr, valueName, RRF_RT_REG_BINARY, nullptr, nullptr, &count) !=
            ERROR_SUCCESS ||
        !count || count > limit)
        return;
    vector<uint8_t> bytes(count);
    if (RegGetValueW(root, nullptr, valueName, RRF_RT_REG_BINARY, nullptr, bytes.data(), &count) !=
            ERROR_SUCCESS ||
        count != bytes.size())
        return;
    if (auto result = decode(bytes))
        *this = std::move(*result);
}
void LivingSetup::save(HKEY root) const {
    const auto data = encode();
    if (!data.empty() && data.size() <= limit)
        RegSetValueExW(root, valueName, 0, REG_BINARY, data.data(), DWORD(data.size()));
}
} // namespace win
