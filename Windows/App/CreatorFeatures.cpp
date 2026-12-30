#include "CreatorRoom.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;
namespace {
// "Both" is an editing target, not a link. Selecting it cannot silently
// collapse a previously asymmetric design.
int sideValue(int side, int left, int right) {
    return side == 0 && left != right ? -1 : side == 2 ? right : left;
}
void setSides(int side, int &left, int &right, int value) {
    if (side != 2)
        left = value;
    if (side != 1)
        right = value;
}
int eyeShape(Ui &u, Box box, int selected) {
    constexpr auto key = id("detail eye shape");
    static const vector<wstring> styles{L"Inherit", L"Round", L"Oval", L"Almond", L"Cushion", L"Sleepy"};
    vector<Box> boxes;
    for (int i = 0; i < 6; ++i)
        boxes.push_back(column(row(box, box.y + 36 * (i / 3), 31), i % 3, 3, 5));
    return u.choice(
        key, boxes, selected,
        [&](int i, const Box &at, bool on, double lit, bool focus) {
            const auto ink = on ? u.look.onStrong() : u.look.ink();
            u.fill(at, on ? u.look.strong() : mix(u.look.pale(), u.look.paleLit(), lit), 10);
            const auto control = Ui::choiceKey(key, i);
            u.describe(control, at, styles[i], Ui::Role::Option, on, key);
            const Spot center{at.x + 13, at.middle().y};
            if (!i) {
                u.icon(Icon::Restore, center, 13, ink);
            } else {
                if (i == 4)
                    u.fill(Box::around(center, 13, 13), ink, 4);
                else {
                    vector<Spot> oval;
                    for (int j = 0; j < 32; ++j) {
                        const double t = 2 * BrushMark::pi * j / 32;
                        const double x = std::cos(t), y = std::sin(t);
                        const double height = i == 3 ? 5 * (1. - .5 * std::abs(x)) : 6.5;
                        oval.push_back(center + Spot{x * (i == 2 ? 4.8 : 7.),
                                                     height * y + (i == 5 ? 2.5 * x : 0.)});
                    }
                    u.shape(oval, ink);
                }
                u.disc(center, 2.5, on ? u.look.strong() : u.look.pale());
            }
            Box words{at.x + 22, at.y, at.w - 25, at.h};
            u.words(styles[i], words, u.fitted(styles[i], {12.5, 740}, words.w, .8), ink, Side::Middle);
            if (focus)
                u.focusRing(at, 10, 1);
        },
        {}, 3);
}
} // namespace

void CreatorRoom::detailTools(Ui &u, Box area) {
    const auto tab = u.segments(id("detail tabs"), {area.x, area.y, area.w - 7, 35},
                                {L"Eyes", L"Brows", L"Ears", L"Fur", L"Hair"}, int(detailPage));
    if (tab >= 0 && tab != int(detailPage)) {
        detailPage = DetailTab(tab);
        book.end();
        u.jump(id("detail list"), 0);
        camera = Camera::Edit;
        message.clear();
    }
    area.y += 42;
    area.h -= 42;
    MakerList list(u, id("detail list"), detailFocus, area, detailHeight);
    const Box box = list.content();
    const double bottom = detailContent(u, box);
    list.end();
    const double height = std::ceil(bottom - box.y + 10.);
    if (detailHeight != height)
        detailHeight = height, u.again();
}

int CreatorRoom::detailColor() const {
    const auto &d = book.design().detail;
    const auto &f = book.finish();
    const auto &colors = book.design().expressions.tints;
    if (detailPage == DetailTab::Eyes) {
        if (eyeSide == 2 && colors[FaceArt::OtherIris])
            return *colors[FaceArt::OtherIris];
        if (eyeSide == 2 && f.otherEye)
            return int(*f.otherEye);
        if (colors[FaceArt::Iris])
            return *colors[FaceArt::Iris];
        if (f.eyes)
            return int(*f.eyes);
        if (const auto *look = f.design(source->name))
            return int(look->info.iris);
        return rgb({source->eye[0], source->eye[1], source->eye[2]});
    }
    if (detailPage == DetailTab::Brows)
        return d.browColor >= 0 ? d.browColor : 0x302834;
    if (detailPage == DetailTab::Hair && d.hairColor >= 0)
        return d.hairColor;
    return d.furColor >= 0 ? d.furColor : int(f.coat.value_or(0xbf8963));
}
void CreatorRoom::tintDetail(Ui &u, std::optional<int> color) {
    auto change = book.design();
    auto &d = change.detail;
    switch (detailPage) {
    case DetailTab::Eyes:
        // The rig inherits the first tint when the second is not specified.
        // Pin that inherited color before changing the left eye on its own.
        if (eyeSide == 1 && !change.expressions.tints[FaceArt::OtherIris] && !book.finish().otherEye) {
            const int inherited = detailColor();
            if (color != change.expressions.tints[FaceArt::Iris])
                change.expressions.tints[FaceArt::OtherIris] = inherited;
        }
        if (eyeSide != 2)
            change.expressions.tints[FaceArt::Iris] = color;
        if (eyeSide != 1)
            change.expressions.tints[FaceArt::OtherIris] = color;
        break;
    case DetailTab::Brows:
        d.browColor = color.value_or(-1);
        break;
    case DetailTab::Fur:
        d.furColor = color.value_or(-1);
        break;
    case DetailTab::Hair:
        d.hairColor = color.value_or(-1);
        break;
    case DetailTab::Ears:
        return;
    }
    book.change(std::move(change));
    u.again();
}
void CreatorRoom::resetDetail(Ui &u) {
    auto change = book.design();
    auto &d = change.detail;
    switch (detailPage) {
    case DetailTab::Eyes:
        setSides(eyeSide, d.eyeL, d.eyeR, 0);
        if (eyeSide != 2)
            change.expressions.tints[FaceArt::Iris].reset();
        if (eyeSide != 1)
            change.expressions.tints[FaceArt::OtherIris].reset();
        if (eyeSide == 0)
            d.pupil = 0;
        break;
    case DetailTab::Brows:
        d.brow = d.lash = 0;
        d.browColor = -1;
        break;
    case DetailTab::Ears:
        setSides(earSide, d.earL, d.earR, 0);
        setSides(earSide, d.lengthL, d.lengthR, 0);
        setSides(earSide, d.tiltL, d.tiltR, 0);
        break;
    case DetailTab::Fur:
        d.fur = d.earTufts = d.cheekTufts = d.mane = 0;
        d.furColor = -1;
        break;
    case DetailTab::Hair:
        d.hair = 0;
        d.hairColor = -1;
        break;
    }
    book.change(std::move(change));
    u.again();
}

double CreatorRoom::detailContent(Ui &u, Box b) {
    double y = b.y;
    // Copy only the small detail block while displaying a page. An unchanged
    // slider should never copy the pet's paint layers or drawing timelines.
    auto d = book.design().detail;
    const auto commit = [&] {
        if (d == book.design().detail)
            return;
        if (u.in.held)
            book.begin();
        auto copy = book.design();
        copy.detail = d;
        book.change(std::move(copy));
        u.again();
    };
    const auto heading = [&](const wchar_t *title) {
        label(u, row(b, y, 23), title, 14, 800);
        y += 25;
    };
    const auto description = [&](const wchar_t *message) {
        const auto h = u.high(message, {13, 580}, b.w);
        u.paragraph(message, row(b, y, h), {13, 580}, u.look.soft());
        y += h + 8;
    };
    const auto options = [&](const char *name, const vector<wstring> &names, int &index) {
        const int next = u.segments(id(name), row(b, y, 34), names, index);
        if (next >= 0)
            index = next;
        y += 40;
    };
    const auto sides = [&](int &side) {
        options("detail side", {L"Both", L"Pet’s left", L"Pet’s right"}, side);
        hint(u, row(b, y, 18), L"Facing you, the pet’s left is on your right.", Side::Middle);
        y += 24;
    };
    const auto color = [&](const wchar_t *name, bool set) {
        commit();
        label(u, {b.x, y, b.w - 98, 28}, name, 14, 800);
        if (button(u, id("detail auto color"), {b.right() - 96, y, 96, 28}, L"Automatic", Icon::None,
                   !set, set))
            tintDetail(u, {});
        y += 30;
        swatches(u, row(b, y, 34));
        y += 37;
    };
    if (detailPage == DetailTab::Eyes) {
        const auto &art = book.design().expressions;
        if (art.kind(FaceArt::Eyes) <= 0) {
            heading(L"Individual eyes & pupils");
            description(art.kind(FaceArt::Eyes) == -1
                            ? L"Switch to 3D eyes to shape each side. Your drawings stay in 3D & drawn."
                            : L"Start with a 3D pair, then give each eye its own shape and color.");
            if (button(u, id("detail enable eyes"), row(b, y, 38), L"Use 3D eyes", Icon::Check, true)) {
                auto change = book.design();
                change.expressions.style[FaceArt::Eyes] = 1;
                book.change(std::move(change));
                u.again();
            }
            return y + 42;
        }
        sides(eyeSide);
        const int now = sideValue(eyeSide, d.eyeL, d.eyeR);
        const int shape = eyeShape(u, row(b, y), now);
        if (shape >= 0 && shape != now)
            setSides(eyeSide, d.eyeL, d.eyeR, shape);
        y += 73;
        heading(L"Pupils  ·  Both eyes");
        options("detail pupil", {L"Round", L"Slit", L"Heart", L"Star", L"Wide"}, d.pupil);
        const bool tinted = (eyeSide != 2 && art.tints[FaceArt::Iris]) ||
                            (eyeSide != 1 && art.tints[FaceArt::OtherIris]);
        color(L"Iris color", tinted);
        hint(u, row(b, y, 20), L"Inherit uses the shape from 3D & drawn.");
        y += 22;
    } else if (detailPage == DetailTab::Brows) {
        heading(L"Eyebrows");
        options("detail brow", {L"None", L"Soft", L"Bold", L"Curious", L"Earnest"}, d.brow);
        heading(L"Lashes");
        options("detail lash", {L"None", L"Flick", L"Fan", L"Double"}, d.lash);
        color(L"Brow color", d.browColor >= 0);
        description(L"Try Blink or Call in Motion to check the expression.");
    } else if (detailPage == DetailTab::Ears) {
        sides(earSide);
        heading(L"Ear shape");
        int shape = sideValue(earSide, d.earL, d.earR);
        options("detail ear shape", {L"Natural", L"Point", L"Round", L"Fold", L"Sweep"}, shape);
        if (shape >= 0)
            setSides(earSide, d.earL, d.earR, shape);
        const auto adjust = [&](const char *key, const wchar_t *name, int &left, int &right) {
            int current = earSide == 2 ? right : left;
            if (slider(u, id(key), row(b, y, 35), name, current, -100, 100))
                setSides(earSide, left, right, current);
            y += 39;
        };
        adjust("detail length", L"Length", d.lengthL, d.lengthR);
        adjust("detail tilt", L"Tilt", d.tiltL, d.tiltR);
        commit();
        description(earSide == 0 && (d.lengthL != d.lengthR || d.tiltL != d.tiltR)
                        ? L"The sides differ. Moving a slider applies that setting to both ears."
                        : L"Turn the pet to check the fold and the slope of each ear.");
    } else if (detailPage == DetailTab::Fur) {
        heading(L"Mane");
        options("detail mane", {L"None", L"Ruff", L"Full", L"Tousled"}, d.mane);
        const auto volume = [&](const char *key, const wchar_t *name, int &amount) {
            slider(u, id(key), row(b, y, 33), name, amount, 0, 100, 1, L"%");
            y += 36;
        };
        volume("detail fur", L"Fullness", d.fur);
        volume("detail ear tufts", L"Ear tufts", d.earTufts);
        volume("detail cheek tufts", L"Cheek tufts", d.cheekTufts);
        color(L"Fur color", d.furColor >= 0);
    } else {
        heading(L"Hairstyle");
        options("detail hair", {L"None", L"Sweep", L"Crest", L"Bob", L"Curls"}, d.hair);
        color(L"Hair color", d.hairColor >= 0);
        description(book.finish().coversHair()
                        ? L"Your headwear covers this hairstyle. Remove the hat or its base to see your "
                          L"saved hair."
                        : L"Choose Side or Back below the preview to see the shape from another angle.");
    }
    return y;
}
} // namespace win
