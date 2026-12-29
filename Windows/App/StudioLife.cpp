#include "Prefs.hpp"

namespace win {
bool SavedLook::fits(const Prefs &p) const {
    return body == p.base(p.cat) && !p.profile().fit &&
           (!finish.hasSet() || p.movement() == p.family()) &&
           (finish.lookKey.empty() || finish.design(body)) && finish.validSet(p.family());
}
bool SavedLook::matches(const Prefs &p) const {
    return fits(p) && finish == p.profile().finish && page == p.profile().page;
}
Profile SavedLook::dressed(const Profile &original) const {
    Profile next = original;
    next.finish = finish;
    next.page = page;
    next.face.clear(); // Repaint with the active pet's own movement rig.
    return next;
}
const Lookbook::Shelf &Lookbook::forPet(const wstring &id) const {
    static const Shelf empty;
    const auto it = shelves.find(id);
    return it == shelves.end() ? empty : it->second;
}
bool Lookbook::capture(const Prefs &p, const wstring &name) {
    const auto title = letters::clean(name);
    const auto &items = forPet(p.cat);
    // Titles are labels. Two versions with the same title have separate slots.
    if (p.profile().fit || items.size() >= limit || title.empty())
        return false;
    SavedLook item{title, p.base(p.cat), p.profile().finish, p.profile().page};
    if (!item.fits(p))
        return false;
    auto &book = shelves[p.cat];
    book.insert(book.begin(), std::move(item));
    return true;
}
std::optional<Lookbook::Removal> Lookbook::remove(const wstring &id, size_t index) {
    auto it = shelves.find(id);
    if (it == shelves.end() || index >= it->second.size())
        return {};
    auto &items = it->second;
    Removal removed{id, index, std::move(items[index])};
    items.erase(items.begin() + index);
    if (items.empty())
        shelves.erase(it);
    return removed;
}
bool Lookbook::restore(const Removal &removed) {
    const auto &items = forPet(removed.pet);
    if (items.size() >= limit || removed.look.title.empty())
        return false;
    auto &book = shelves[removed.pet];
    book.insert(book.begin() + std::min(book.size(), removed.index), removed.look);
    return true;
}

void Routines::sanitize() {
    if (minutes < 1 || minutes > 120)
        minutes = 25;
    if (favorite < 1 || favorite > sc_trick_count())
        favorite = SCTrickHighFive;
    if (std::find(std::begin(intervals), std::end(intervals), every) == std::end(intervals))
        every = 0;
}
void FocusClock::start(double t, const Routines &r, bool takeBreak) {
    phase = takeBreak ? Break : Focus;
    paused = false;
    rest = takeBreak;
    duration = (rest ? Routines::rest : std::clamp(r.minutes, 1, 120)) * 60.;
    end = t + duration;
    held = 0;
}
void FocusClock::pause(double t) {
    if (!running() || left(t) == 0)
        return;
    if (paused)
        end = t + held;
    else
        held = left(t);
    paused = !paused;
}
bool FocusClock::advance(double t) {
    if (paused || !running() || t < end)
        return false;
    phase = Done;
    return true;
}
wstring FocusClock::remaining(double t, int minutes) const {
    const int seconds = phase == Ready ? minutes * 60 : int(std::ceil(left(t)));
    const auto digits = [](int n) { return (n < 10 ? L"0" : L"") + std::to_wstring(n); };
    return digits(seconds / 60) + L":" + digits(seconds % 60);
}

vector<wstring> Rotation::installed(const Prefs &p) {
    vector<wstring> names;
    for (const auto &file : CatFile::all())
        if (p.favoritePets.contains(file.name) && file.available())
            names.push_back(file.name);
    return names;
}
bool Rotation::next(Prefs &p) {
    const auto favorites = installed(p);
    if (favorites.size() < 2)
        return false;
    auto it = std::find(favorites.begin(), favorites.end(), p.cat);
    if (it == favorites.end() || ++it == favorites.end())
        it = favorites.begin();
    if (*it == p.cat)
        return false;
    const auto choice = *it;
    p.choose(choice);
    return p.cat == choice;
}
void Rotation::reset(const Prefs &p, double t) {
    interval = p.routines.every;
    due = interval ? t + interval * 60. : 0;
    showing = p.cat;
}
bool Rotation::advance(Prefs &p, double t, bool safe) {
    if (showing != p.cat || interval != p.routines.every)
        reset(p, t);
    if (!interval || t < due)
        return false;
    if (!safe || !p.enabled || !p.restoreID.empty()) {
        due = t + 30;
        return false;
    }
    // A single favorite never forces the user off the pet they just chose.
    const bool moved = next(p);
    reset(p, t);
    return moved;
}

int DeskTricks::decide(double t, double idle, const wstring &pet, const Routines &r, double stand,
                       bool safe, bool interrupt, bool occasional) {
    if (idle < .12 || interrupt)
        performed = false;
    if (pending.kind) {
        if (pending.pet != pet || t >= pending.until || interrupt) {
            pending = {};
            return 0;
        }
        if (!safe || idle < .18)
            return 0;
        return pending.kind;
    }
    if (!occasional || !r.idleTricks || !safe || interrupt || performed || t < earliest ||
        idle < threshold(stand) || idle >= std::min(9., stand - .08))
        return 0;
    return r.favorite;
}

bool StudioLife::play(const wstring &pet, int kind, double t) {
    if (kind < 1 || kind > sc_trick_count())
        return false;
    trick = kind;
    side = -side;
    performer = pet;
    started = t;
    return true;
}
bool StudioLife::playing(const wstring &pet, double t) const {
    return performer == pet && t >= started && t - started < sc_trick_seconds(trick);
}
double StudioLife::phase(const wstring &pet, double t, bool reduced) const {
    return !reduced && playing(pet, t) ? (t - started) / sc_trick_seconds(trick) : sc_trick_peak(trick);
}
} // namespace win
