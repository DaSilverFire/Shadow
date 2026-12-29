#include "FaceSequence.hpp"

namespace win {
FaceSequence::FaceSequence(CreatorBook &history, bool pale) : book(history), light(pale) {
    for (int i = 0; i < FaceArt::Count; ++i)
        if (art().kind(i) == -1) { channel_ = i; return; }
    for (int i = 0; i < FaceArt::Count; ++i)
        if (art().kind(i) > 0) { channel_ = i; return; }
}
vector<int> FaceSequence::indices() const {
    vector<int> order;
    for (int i = 0; i < int(frames().size()); ++i)
        if (frames()[i].track == track_) order.push_back(i);
    return order;
}
int FaceSequence::position() const {
    return std::clamp(position_, 0, std::max(0, int(indices().size()) - 1));
}
int FaceSequence::index() const {
    const auto order = indices();
    return order.empty() ? -1 : order[std::clamp(position_, 0, int(order.size()) - 1)];
}
const FaceFrame *FaceSequence::current() const {
    const auto i = index();
    return i < 0 ? nullptr : &frames()[i];
}
FrameSelection FaceSequence::pin() const {
    return kind() == -1 && index() >= 0 ? FrameSelection{channel_, index()} : FrameSelection{};
}
void FaceSequence::channel(int i) {
    if (i < 0 || i >= FaceArt::Count) return;
    end();
    channel_ = i;
    seek(SCExpressionNeutral);
}
void FaceSequence::seek(int track, int pos) {
    if (track < SCExpressionSleep || track >= SCClipCount) return;
    end();
    track_ = track;
    position_ = std::clamp(pos, 0, std::max(0, int(indices().size()) - 1));
}
bool FaceSequence::update(FaceArt next) {
    if (!next.valid()) return false;
    auto design = book.design();
    design.expressions = std::move(next);
    book.change(std::move(design));
    return true;
}
bool FaceSequence::choose(int style) {
    if (style < -1 || style > 3) return false;
    end();
    auto a = art();
    a.style[channel_] = style ? std::optional<int>(style) : std::nullopt;
    if (style == -1 && a.frames[channel_].empty()) a.frames[channel_].push_back(FaceArt::starter(channel_, light));
    if (!update(std::move(a))) return false;
    seek(SCExpressionNeutral);
    return true;
}
bool FaceSequence::reset() {
    end();
    auto a = art();
    a.style[channel_].reset();
    a.frames[channel_].clear();
    if (channel_ == FaceArt::Eyes) {
        a.tints[FaceArt::Iris].reset();
        a.tints[FaceArt::OtherIris].reset();
    } else a.tints[channel_ == FaceArt::Nose ? FaceArt::NoseTint : FaceArt::MouthTint].reset();
    seek(SCExpressionNeutral);
    return update(std::move(a));
}
bool FaceSequence::color(int which, std::optional<int> color) {
    if (which < 0 || which >= FaceArt::Colors) return false;
    auto a = art();
    a.tints[which] = color;
    return update(std::move(a));
}
bool FaceSequence::insert(bool copy) {
    if (kind() != -1 || frames().size() >= FaceArt::frameLimit) return false;
    end();
    const int i = index(), n = i < 0 ? 0 : position() + 1;
    FaceFrame added;
    if (copy) {
        if (i >= 0) added = frames()[i];
        else {
            const auto base = std::find_if(frames().begin(), frames().end(),
                                           [](const auto &f) { return f.track == SCExpressionNeutral; });
            if (base == frames().end()) return false;
            added = *base;
        }
    }
    added.track = track_;
    auto a = art();
    auto &sequence = a.frames[channel_];
    sequence.insert(i < 0 ? sequence.end() : sequence.begin() + i + 1, std::move(added));
    if (!update(std::move(a))) return false;
    seek(track_, n);
    return true;
}
bool FaceSequence::erase(bool autoTrack) {
    end();
    const int i = index();
    if (i < 0 || (track_ == SCExpressionNeutral && (autoTrack || indices().size() == 1))) return false;
    auto a = art();
    auto &sequence = a.frames[channel_];
    if (autoTrack) std::erase_if(sequence, [&](const auto &f) { return f.track == track_; });
    else sequence.erase(sequence.begin() + i);
    if (!update(std::move(a))) return false;
    seek(track_, position_);
    return true;
}
bool FaceSequence::move(int delta) {
    end();
    const auto seq = indices();
    const int from = position(), to = from + delta;
    if (to < 0 || to >= int(seq.size()) || from == to) return false;
    auto a = art();
    std::swap(a.frames[channel_][seq[from]], a.frames[channel_][seq[to]]);
    if (!update(std::move(a))) return false;
    position_ = to;
    return true;
}
bool FaceSequence::replace(int i, FaceFrame frame) {
    if (i < 0 || i >= int(frames().size()) || frame.track != track_) return false;
    auto a = art();
    a.frames[channel_][i] = std::move(frame);
    return update(std::move(a));
}
bool FaceSequence::clear() {
    end();
    if (!current()) return false;
    auto f = *current();
    f.drawing.reset();
    return replace(index(), std::move(f));
}
bool FaceSequence::duration(int ticks) {
    if (!current() || penDown()) return false;
    auto f = *current();
    f.ticks = ticks;
    return replace(index(), std::move(f));
}
bool FaceSequence::start(int rgb, double width, double opacity, bool erasing, bool mirror) {
    if (kind() != -1 || !current() || drawing) return false;
    const auto &f = *current();
    const size_t copies = mirror ? 2 : 1;
    const auto room = std::min(FaceFrame::pointLimit - f.points(), FaceArt::totalLimit - art().points()) / copies;
    if (!room || f.lines().size() + copies > FaceFrame::lineLimit) return false;
    drawing = Stroke{f, {rgb, width, opacity, erasing, {}}, channel_, index(), room, mirror};
    book.begin();
    return true;
}
bool FaceSequence::append(const vector<InkPoint> &points, double width, double height) {
    if (!drawing || drawing->channel != channel_ || drawing->index != index()) return false;
    auto &stroke = *drawing;
    auto &path = stroke.line.points;
    const auto before = path.size();
    bool fits = true;
    for (auto p : points) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) continue;
        p.x = std::clamp(p.x, 0., 1.);
        p.y = std::clamp(p.y, 0., 1.);
        if (!path.empty() && std::hypot((p.x - path.back().x) * width, (p.y - path.back().y) * height) < .75) continue;
        if (path.size() == stroke.room) { fits = false; break; }
        path.push_back(p);
    }
    if (path.size() == before) return fits;
    auto frame = stroke.original;
    FaceFrame::Lines lines = frame.lines();
    lines.push_back(stroke.line);
    if (stroke.mirror) lines.push_back(stroke.line.reflected());
    frame.replace(std::move(lines));
    return replace(stroke.index, std::move(frame)) && fits;
}
void FaceSequence::end(bool commit) {
    if (!drawing) return;
    drawing.reset();
    if (commit) book.end();
    else book.cancel();
}
} // namespace win
