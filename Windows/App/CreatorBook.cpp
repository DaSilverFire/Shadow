#include "CreatorBook.hpp"

namespace win {
CreatorBook::CreatorBook(const Finish &f) : original(f) {
    page.finish = f;
    if (!design().parts.empty()) chooseMount(design().parts.back().mount);
    else if (!design().detail.decals.empty()) chooseMount(design().detail.decals.back().mount);
}
void CreatorBook::push(Page prior) {
    if (past.size() >= 64) past.pop_front();
    past.push_back(std::move(prior));
    next.clear();
}
void CreatorBook::checkSelection() {
    if (!decal()) {
        page.decal = -1;
        const auto &marks = design().detail.decals;
        for (int i = 0; i < int(marks.size()); ++i)
            if (marks[i].mount == page.mount) page.decal = i;
    }
    if (part()) return;
    page.selected = -1;
    for (int i = 0; i < int(design().parts.size()); ++i)
        if (design().parts[i].mount == page.mount) page.selected = i;
}
void CreatorBook::begin() {
    if (!start) start = page;
}
void CreatorBook::end() {
    if (start && page.finish != start->finish) push(std::move(*start));
    start.reset();
    stamp = -1;
}
void CreatorBook::cancel() {
    if (start) {
        page = std::move(*start);
        start.reset();
        ++revision;
    }
    stamp = -1;
}
void CreatorBook::undo(bool redo) {
    if (start) {
        if (redo) return;
        if (start->finish == page.finish) { cancel(); return; }
        // Commit the segment received before Ctrl+Z so Redo can restore it.
        end();
    }
    auto &from = redo ? next : past;
    if (from.empty()) return;
    auto &to = redo ? past : next;
    to.push_back(std::move(page));
    page = std::move(from.back());
    from.pop_back();
    ++revision;
}
void CreatorBook::assign(Finish f) {
    if (page.finish == f) return;
    if (!start) push(page);
    page.finish = std::move(f);
    checkSelection();
    ++revision;
}
void CreatorBook::change(CreatorDesign d) {
    if (d.dabs.empty()) d.topology = 0;
    if (!d.valid()) return;
    auto f = page.finish;
    f.creator = CreatorRef(std::move(d));
    assign(std::move(f));
}
void CreatorBook::restore(const Finish &f) {
    end();
    assign(f);
    if (!design().parts.empty()) chooseMount(design().parts.back().mount);
}
void CreatorBook::layer(int n) {
    if (n < 0 || n >= CreatorDesign::layers) return;
    end();
    page.layer = n;
}
void CreatorBook::shiftLayer(int step) {
    const int dest = layer() + step;
    if (dest < 0 || dest >= CreatorDesign::layers) return;
    end();
    auto d = design();
    for (auto &m : d.dabs)
        if (m.layer == layer()) m.layer = dest;
        else if (m.layer == dest) m.layer = layer();
    change(std::move(d));
    page.layer = dest;
}
void CreatorBook::clearLayer(bool all) {
    end();
    auto d = design();
    std::erase_if(d.dabs, [&](const auto &m) { return all || m.layer == layer(); });
    change(std::move(d));
}
bool CreatorBook::mark(const vector<BrushMark> &stroke, uint64_t topology) {
    if (!topology || stroke.empty() || (design().topology && design().topology != topology) ||
        stroke.size() + design().dabs.size() > CreatorDesign::markLimit) return false;
    if (stamp >= 0) end();
    auto d = design();
    d.topology = topology;
    for (auto m : stroke) {
        m.layer = layer();
        if (!m.valid()) return false;
        d.dabs.push_back(m);
    }
    change(std::move(d));
    return true;
}
bool CreatorBook::setStamp(const BrushMark &m, uint64_t topology, int existing) {
    if (!m.shape || m.erase || !m.valid() || !topology ||
        (design().topology && design().topology != topology)) return false;
    auto d = design();
    d.topology = topology;
    if (stamp < 0) {
        if (existing >= 0) {
            if (existing >= int(d.dabs.size()) || !d.dabs[existing].shape || d.dabs[existing].erase) return false;
            begin();
            page.layer = d.dabs[existing].layer;
            stamp = existing;
        } else {
            if (d.dabs.size() >= CreatorDesign::markLimit) return false;
            begin();
            stamp = int(d.dabs.size());
            d.dabs.push_back(m);
        }
    }
    d.dabs[stamp] = m;
    d.dabs[stamp].layer = layer();
    change(std::move(d));
    return true;
}
void CreatorBook::removeStamp() {
    if (stamp < 0) return;
    auto d = design();
    d.dabs.erase(d.dabs.begin() + stamp);
    change(std::move(d));
    end();
}
const WearPart *CreatorBook::part() const {
    const int i = page.selected;
    if (i < 0 || i >= int(design().parts.size()) || design().parts[i].mount != page.mount) return nullptr;
    return &design().parts[i];
}
vector<int> CreatorBook::indices() const {
    vector<int> index;
    for (int i = 0; i < int(design().parts.size()); ++i)
        if (design().parts[i].mount == page.mount) index.push_back(i);
    return index;
}
vector<WearPart> CreatorBook::item() const {
    vector<WearPart> parts;
    for (const auto &p : design().parts)
        if (p.mount == page.mount) parts.push_back(p);
    return parts;
}
void CreatorBook::chooseMount(int mount) {
    if (mount < SCWearHat || mount > SCWearBackpack) return;
    end();
    page.mount = mount;
    page.selected = page.decal = -1;
    checkSelection();
}
void CreatorBook::select(int index) {
    if (index < 0 || index >= int(design().parts.size())) return;
    end();
    page.selected = index;
    page.mount = design().parts[index].mount;
    checkSelection();
}
void CreatorBook::movePart(int step) {
    if (!part() || !part()->shape || !step) return;
    auto d = design();
    const int stride = step < 0 ? -1 : 1;
    for (int i = page.selected + stride; i >= 0 && i < int(d.parts.size()); i += stride)
        if (d.parts[i].mount == page.mount && d.parts[i].shape) {
            std::swap(d.parts[page.selected], d.parts[i]);
            change(std::move(d));
            page.selected = i;
            return;
        }
}
void CreatorBook::deletePart(bool all) {
    if (!part()) return;
    auto d = design();
    if (all) std::erase_if(d.parts, [&](const auto &p) { return p.mount == page.mount; });
    else d.parts.erase(d.parts.begin() + page.selected);
    change(std::move(d));
}
bool CreatorBook::replacePart(const WearPart &p) {
    if (!part() || !p.valid() || part()->mount != p.mount || part()->shape != p.shape) return false;
    auto d = design();
    d.parts[page.selected] = p;
    change(std::move(d));
    return true;
}
WearPart CreatorBook::newPart(int mount, int shape) {
    constexpr int bases[] = {0, 0xb54b58, 0x3d4569, 0x243d69, 0x358578};
    constexpr int colors[] = {0, 0xf8bc39, 0xf46978, 0xd55263, 0x75caba, 0xfff1d1, 0xc78348, 0xf8d491};
    return {mount, shape, shape ? colors[std::clamp(shape, 0, 7)] : bases[std::clamp(mount, 1, 4)]};
}
CreatorBook::Fit CreatorBook::add(const vector<WearPart> &pieces, bool replace, bool confirmed,
                                  const std::optional<vector<EnamelMark>> &paint) {
    if (pieces.empty()) return Fit::Invalid;
    const int mount = pieces.front().mount;
    auto d = design();
    bool base = false;
    for (const auto &p : pieces) {
        if (!p.valid() || p.mount != mount) return Fit::Invalid;
        if (p.shape == SCWearBase && std::exchange(base, true)) return Fit::Invalid;
    }
    if (replace) std::erase_if(d.parts, [&](const auto &p) { return p.mount == mount; });
    if (paint) {
        if (!replace || std::any_of(paint->begin(), paint->end(), [=](const auto &m) { return m.mount != mount; }))
            return Fit::Invalid;
        auto &marks = d.detail.decals;
        std::erase_if(marks, [=](const auto &m) { return m.mount == mount; });
        if (marks.size() + paint->size() > SCDecalLimit) return Fit::Full;
        marks.insert(marks.end(), paint->begin(), paint->end());
    }
    if (base && !replace && std::any_of(d.parts.begin(), d.parts.end(),
            [&](const auto &p) { return p.mount == mount && !p.shape; })) return Fit::Invalid;
    if (d.parts.size() + pieces.size() > SCWearLimit) return Fit::Full;
    Finish f = page.finish;
    if (f.coversMount(mount)) {
        if (!confirmed) return Fit::Conflict;
        f.uncoverMount(mount);
    }
    // Foundations are always drawn behind their own decorations.
    const int insert = base && !replace ? 0 : int(d.parts.size());
    d.parts.insert(d.parts.begin() + insert, pieces.begin(), pieces.end());
    if (!d.valid()) return Fit::Invalid;
    end();
    f.creator = CreatorRef(std::move(d));
    assign(std::move(f));
    select(insert + int(pieces.size()) - 1);
    return Fit::Ready;
}
bool CreatorBook::duplicate(bool mirror) {
    if (!part() || !part()->shape) return false;
    auto p = *part();
    p.x = mirror ? -p.x : p.x + (p.x <= 80 ? 20 : -20);
    if (mirror) p.tilt = -p.tilt;
    return add({p}, false, false) == Fit::Ready;
}
const EnamelMark *CreatorBook::decal() const {
    const auto &marks = design().detail.decals;
    const int i = page.decal;
    return i >= 0 && i < int(marks.size()) && marks[i].mount == page.mount ? &marks[i] : nullptr;
}
vector<int> CreatorBook::decalIndices() const {
    const auto &marks = design().detail.decals;
    vector<int> indices;
    for (int i = 0; i < int(marks.size()); ++i)
        if (marks[i].mount == page.mount) indices.push_back(i);
    return indices;
}
vector<EnamelMark> CreatorBook::enamel() const {
    vector<EnamelMark> marks;
    for (const auto &m : design().detail.decals)
        if (m.mount == page.mount) marks.push_back(m);
    return marks;
}
void CreatorBook::selectDecal(int i) {
    const auto &marks = design().detail.decals;
    if (i < 0 || i >= int(marks.size()) || marks[i].mount != page.mount) return;
    end();
    page.decal = i;
}
bool CreatorBook::addDecal(const EnamelMark &mark) {
    if (mark.mount != page.mount || design().detail.decals.size() >= SCDecalLimit) return false;
    auto d = design();
    d.detail.decals.push_back(mark);
    if (!d.detail.valid()) return false;
    change(std::move(d));
    page.decal = int(design().detail.decals.size()) - 1;
    return true;
}
bool CreatorBook::replaceDecal(const EnamelMark &mark) {
    if (!decal() || mark.mount != page.mount) return false;
    if (mark == *decal()) return true;
    auto d = design();
    d.detail.decals[page.decal] = mark;
    if (!d.detail.valid()) return false;
    change(std::move(d));
    return true;
}
void CreatorBook::moveDecal(int step) {
    if (!decal() || !step) return;
    end();
    auto d = design();
    auto &marks = d.detail.decals;
    const int stride = step > 0 ? 1 : -1;
    for (int i = page.decal + stride; i >= 0 && i < int(marks.size()); i += stride) {
        if (marks[i].mount != page.mount) continue;
        std::swap(marks[i], marks[page.decal]);
        change(std::move(d));
        page.decal = i;
        return;
    }
}
void CreatorBook::deleteDecal(bool all) {
    if (!decal()) return;
    end();
    auto d = design();
    auto &marks = d.detail.decals;
    if (all) std::erase_if(marks, [&](const auto &m) { return m.mount == page.mount; });
    else marks.erase(marks.begin() + page.decal);
    change(std::move(d));
}
} // namespace win
