#include "FaceDesk.hpp"
#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;
namespace {
constexpr const wchar_t *names[] = {L"Eyes", L"Nose", L"Mouth"};
constexpr int dyes[] = {0xf5b842, 0xf08383, 0x552038};
constexpr const wchar_t *cuts[][3] = {
    {L"Round", L"Oval", L"Almond"}, {L"Button", L"Triangle", L"Heart"}, {L"Smile", L"W", L"Grin"}};
} // namespace

FaceDesk::FaceDesk(CreatorRoom &owner) : room(owner), seq(room.book, room.source->name == L"Shadow") {
    designing = !seq.art().empty();
    mirrored = seq.channel() == FaceArt::Eyes;
}
bool FaceDesk::active() const { return designing && room.mode == CreatorRoom::Face; }
void FaceDesk::stop() { reviewing = loop = false; elapsed = last = 0; }
void FaceDesk::history() {
    if (seq.penDown()) seq.end();
    captured = false;
    stop();
}
void FaceDesk::cancelInk() {
    captured = false;
    seq.end(false);
}
void FaceDesk::show(Ui &u, bool on) {
    history();
    designing = on;
    room.camera = CreatorRoom::Camera::Edit;
    room.chooseCamera(0);
    room.message.clear();
    u.jump(id("expression inspector"), 0);
    u.again();
}
void FaceDesk::confirmReset(Ui &u) {
    history();
    room.open(u, CreatorRoom::Menu::FaceReset);
}
void FaceDesk::channel(Ui &u, int which) {
    history();
    seq.channel(which);
    mirrored = which == FaceArt::Eyes;
    erasing = second = false;
    first = 0;
    u.jump(id("expression inspector"), 0);
    room.message.clear();
    u.again();
}
void FaceDesk::choose(Ui &u, int style) {
    if (seq.kind() == style) return;
    history();
    first = 0;
    if (!seq.choose(style)) room.notice(u, L"Remove a drawing to make room for this feature.");
    else room.message.clear();
    u.again();
}
void FaceDesk::track(Ui &u, int id_) {
    history();
    seq.seek(id_);
    first = 0;
    room.message.clear();
    u.jump(id("expression inspector"), 0);
    u.again();
}
wstring FaceDesk::title(int track) const {
    switch (track) {
    case SCExpressionNeutral: return L"Rest";
    case SCExpressionBlink: return L"Blink";
    case SCExpressionJoy: return L"Happy";
    case SCExpressionCall: return L"Voice";
    case SCExpressionSleep: return L"Sleep";
    default: {
        const auto c = sc_model_clip(room.source->motion(), track);
        return c.title ? wide(c.title) : wide(sc_clip(track).key);
    }
    }
}
int FaceDesk::role() const {
    return seq.channel() == FaceArt::Eyes ? (second ? FaceArt::OtherIris : FaceArt::Iris)
        : seq.channel() == FaceArt::Nose ? FaceArt::NoseTint : FaceArt::MouthTint;
}
int FaceDesk::color() const {
    if (seq.kind() == -1) return penColor;
    const auto &art = seq.art();
    if (art.tints[role()]) return *art.tints[role()];
    const auto &f = room.book.finish();
    if (seq.channel() == FaceArt::Eyes) {
        if (second && f.otherEye) return int(*f.otherEye);
        if (second && art.tints[FaceArt::Iris]) return *art.tints[FaceArt::Iris];
        if (f.eyes) return int(*f.eyes);
        if (auto *d = f.design(room.source->name)) return int(d->info.iris);
        return rgb({room.source->eye[0], room.source->eye[1], room.source->eye[2]});
    }
    if (seq.channel() == FaceArt::Nose && f.regions[FurColors::Nose]) return int(*f.regions[FurColors::Nose]);
    return dyes[seq.channel()];
}
void FaceDesk::setColor(Ui &u, int c) {
    if (seq.kind() == -1) penColor = c, erasing = false;
    else seq.color(role(), c);
    u.again();
}
FrameSelection FaceDesk::pin() const {
    if (!active() || room.compare || room.moving || reviewing) return {};
    return seq.pin();
}
bool FaceDesk::playing() const { return active() && !room.moving && !room.compare && reviewing; }
bool FaceDesk::blink() const { return playing() && seq.track() == SCExpressionBlink; }
int FaceDesk::clip() const {
    switch (seq.track()) {
    case SCExpressionNeutral:
    case SCExpressionBlink: return SCIdle;
    case SCExpressionJoy: return SCPurr;
    case SCExpressionCall: return SCMeow;
    case SCExpressionSleep: return SCSleep;
    default: return seq.track();
    }
}
double FaceDesk::progress() const { return elapsed; }
void FaceDesk::tick(Ui &u) {
    if (!active() || room.compare || room.moving || room.menu != CreatorRoom::Menu::None) {
        stop();
        return;
    }
    const auto *f = seq.current();
    if (loop && (!f || seq.indices().size() < 2)) loop = false;
    if (!loop && !reviewing) return;
    const double dt = last > 0 ? std::clamp(u.now - last, 0., .1) : 0.;
    last = u.now;
    if (loop && f) {
        elapsed += dt;
        const double hold = std::max(.045, .018 * f->ticks);
        if (elapsed >= hold) {
            elapsed -= hold;
            seq.seek(seq.track(), (seq.position() + 1) % int(seq.indices().size()));
        }
        u.again(std::clamp(hold - elapsed, .001, .03));
    } else if (reviewing) {
        const double seconds = blink() ? 1.12 : std::clamp(sc_clip(clip()).seconds, .62, 6.);
        elapsed = std::fmod(elapsed + dt / seconds, 1.);
        u.again(1. / 45);
    }
}
void FaceDesk::controls(Ui &u, Box area) {
    const Box channelRow{area.x, area.y, area.w - 7, 35};
    const auto chosen = u.segments(id("art feature"), channelRow, {L"Eyes", L"Nose", L"Mouth"}, seq.channel());
    if (chosen >= 0 && chosen != seq.channel()) channel(u, chosen);
    const Box modes = row(channelRow, channelRow.bottom() + 7, 32);
    const wchar_t *labels[] = {L"Original", L"3D", L"Draw"};
    const Icon icons[]{Icon::Restore, Icon::Grid, Icon::Pencil};
    for (int i = 0; i < 3; ++i) {
        const bool on = i == 0 ? seq.kind() == 0 : i == 1 ? seq.kind() > 0 : seq.kind() == -1;
        if (button(u, id("art mode", i), column(modes, i, 3, 5), labels[i], icons[i], on) && !on)
            choose(u, i == 0 ? 0 : i == 1 ? 1 : -1);
    }
    area.y += 82;
    area.h -= 82;
    MakerList list(u, id("expression inspector"), lastFocus, area, height);
    const auto b = list.content();
    const double end = seq.kind() == -1 ? frames(u, b) : style(u, b);
    list.end();
    const double wanted = std::ceil(end - b.y + 10.);
    if (height != wanted) height = wanted, u.again();
}
double FaceDesk::style(Ui &u, Box b) {
    double y = b.y;
    const int c = seq.channel();
    if (seq.kind() > 0) {
        label(u, row(b, y, 24), wstring(L"3D ") + (c == FaceArt::Eyes ? L"eyes" : c == FaceArt::Nose ? L"nose" : L"mouth"),
              16, 840);
        y += 30;
        const auto style = u.segments(id("art shape"), row(b, y, 37), {cuts[c][0], cuts[c][1], cuts[c][2]}, seq.kind() - 1);
        if (style >= 0 && style + 1 != seq.kind()) choose(u, style + 1);
        y += 47;
        if (c == FaceArt::Eyes) {
            const int eye = u.segments(id("art iris"), row(b, y, 33), {L"First iris", L"Second iris"}, int(second));
            if (eye >= 0) second = eye == 1;
            y += 41;
        }
        room.swatches(u, row(b, y, 34));
        y += 39;
        const bool tinted = seq.art().tints[role()].has_value();
        if (button(u, id("art original color"), row(b, y, 31), tinted ? L"Use pet color" : L"Using pet color",
                   Icon::Undo, false, tinted)) {
            seq.color(role(), {});
            u.again();
        }
        y += 46;
    } else {
        label(u, row(b, y, 28), wstring(names[c]) + L" · Original", 16, 820);
        y += 34;
    }
    const bool saved = !seq.frames().empty();
    if (saved) {
        const auto count = std::to_wstring(seq.frames().size());
        hint(u, row(b, y, 23), count + (seq.frames().size() == 1 ? L" saved drawing" : L" saved drawings"));
        y += 30;
        if (button(u, id("art reopen"), row(b, y, 34), L"Reopen drawings", Icon::Pencil)) choose(u, -1);
        y += 46;
    }
    const auto text = seq.kind() > 0 ?
        L"The new part follows the face in motion. Choose Draw to animate this feature frame by frame." :
        L"Keep this feature, choose a 3D shape or draw it by hand. Eyes, nose and mouth can each use a different style.";
    u.paragraph(text, row(b, y, 83), {13.5, 560}, u.look.soft());
    return y + u.high(text, {13.5, 560}, b.w) + 4;
}
} // namespace win
