#include "CreatorRoom.hpp"
#include "FaceDesk.hpp"
#include "CreatorControls.hpp"

namespace win {
using namespace workshop;
namespace {
double distance(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
void marker(Ui &u, Spot at, bool hot, bool ghost = false) {
    const double radius = hot ? 10 : 8;
    u.ring(at, radius + 1.7, with(Look::soot, .72), 5.);
    u.ring(at, radius, with(white, .96), 2.6);
    u.ring(at, radius - 1.3, with(u.look.eye, ghost ? .48 : .95), 1.5);
    if (hot) u.disc(at, 1.8, with(white));
}
int amount(int original, double change) { return std::clamp(original + int(std::lround(change)), -100, 100); }
} // namespace

void CreatorRoom::actions(Ui &u, Stage &s) {
    const bool over = u.over(s.area) && !s.mini.has(u.in.at);
    if (over && u.in.pressed) {
        startYaw = yaw;
        startPan = pan;
        down = previous = u.in.at;
        if ((u.in.pressed & SCMiddle) || u.in.shift) drag = Drag::Pan;
        else if ((u.in.pressed & SCSecondary) || u.in.space || camera == Camera::Turn) drag = Drag::Turn;
        else if (camera == Camera::Pan) drag = Drag::Pan;
        else if (compare || fullLook || moving || editor->active() || editingDetail() ||
                 (mode == Wearables && accessory == AccessoryTab::Motion)) drag = Drag::Turn;
    }
    if (drag == Drag::Turn) {
        yaw = std::remainder(startYaw + (u.in.at.x - down.x) * 4.4 / s.side, 2 * BrushMark::pi);
        if (view != 3) view = -1;
        u.again();
    } else if (drag == Drag::Pan) {
        pan = startPan + (u.in.at - down);
        u.again();
    } else if (!compare && !moving && !fullLook && camera == Camera::Edit) {
        if (mode == Paint && s.hit.surface) paintDrag(u, s);
        if (mode == Face && !editor->active() && !editingDetail() && s.hit.pose.boneCount) faceDrag(u, s);
        if (paintingItem()) decalDrag(u, s);
        else if (mode == Wearables && accessory == AccessoryTab::Build) wearDrag(u, s);
    }
    if (!u.in.held && drag != Drag::None) {
        if (book.stamping() < 0) book.end();
        drag = Drag::None;
        u.again();
    }
}

void CreatorRoom::faceDrag(Ui &u, const Stage &s) {
    const auto &p = s.hit.points;
    const SCPoint *handles = feature == Eyes ? p.eyes : feature == Ears ? p.ears :
                             feature == Cheeks ? p.cheeks : feature == Muzzle ? p.muzzle : &p.nose;
    const int count = feature == Nose ? 1 : 2;
    const bool both = std::cos(yaw) > .44;
    if (std::cos(yaw) < -.17 && drag != Drag::Feature) return;
    int closest = -1;
    double least = 21;
    for (int i = 0; i < count; ++i) {
        if (count == 2 && !both && i != (std::sin(yaw) < 0 ? 0 : 1)) continue;
        const Spot at = s.at(handles[i]);
        if (!s.area.in(7).has(at) || s.mini.has(at)) continue;
        const double d = distance(u.in.at, at);
        if (d < least) closest = i, least = d;
        marker(u, at, drag == Drag::Feature ? i == hand : d < 17);
    }
    if (u.over(s.area) && !s.mini.has(u.in.at) && (u.in.pressed & SCPrimary) && drag == Drag::None) {
        if (closest < 0) {
            drag = Drag::Turn;
            return;
        }
        hand = closest;
        initial = book.design().face;
        book.begin();
        drag = Drag::Feature;
    }
    if (drag != Drag::Feature) return;
    const auto delta = u.in.at - down;
    const double factor = 100. / std::max(38., .32 * s.hit.pose.span);
    const double along = delta.x * factor * (hand ? -1. : 1.);
    const double up = -delta.y * factor;
    auto face = initial;
    const auto move = [&](int n, double change) { face[n] = amount(initial[n], change); };
    switch (feature) {
    case Eyes: move(FacePlan::Spacing, along); move(FacePlan::Height, up); break;
    case Ears: move(FacePlan::Spread, along); move(FacePlan::Tilt, up); break;
    case Cheeks: move(FacePlan::Cheeks, along); break;
    case Muzzle: move(FacePlan::Width, along); move(FacePlan::Length, -up); break;
    case Nose: move(FacePlan::Nose, up); break;
    }
    if (face != book.design().face) {
        auto d = book.design();
        d.face = face;
        book.change(std::move(d));
        u.again();
    }
}

void CreatorRoom::wearDrag(Ui &u, const Stage &s) {
    if (u.over(s.area) && !s.mini.has(u.in.at) && (u.in.pressed & SCPrimary) && drag == Drag::None) {
        if (!book.part() || book.finish().coversMount(book.mount())) {
            drag = Drag::Turn;
            return;
        }
        heldPart = *book.part();
        book.begin();
        drag = Drag::Part;
    }
    if (drag != Drag::Part) return;
    const double unit = s.pose.span / u.k;
    const auto delta = u.in.at - down;
    const bool foundation = heldPart.shape == SCWearBase;
    const double across = heldPart.mount == SCWearGlasses ? .49 : .31;
    const double dir = std::cos(yaw) * (heldPart.mount == SCWearBackpack ? -1. : 1.) >= 0 ? 1 : -1;
    WearPart changed = heldPart;
    changed.x = amount(heldPart.x, dir * delta.x * 100 / std::max(22., unit * (foundation ? .17 : across)));
    changed.y = amount(heldPart.y, -delta.y * 100 / std::max(22., unit * (foundation ? .1 : .17)));
    if (book.replacePart(changed)) u.again();
}

// Read one pixel of this page only, after the pet and before the brush rings.
// Never sample the screen or another window.
void CreatorRoom::pickup(Ui &u, const Stage &s) {
    SCPaintHit hit{};
    if (!s.pick(u.in.at, hit)) {
        notice(u, L"Pick a point on the coat.");
        return;
    }
    const UINT x = UINT(std::floor(u.in.at.x * u.k)), y = UINT(std::floor(u.in.at.y * u.k));
    if (!u.page->texture || x >= UINT(u.page->size.wide) || y >= UINT(u.page->size.high)) return;
    D3D11_TEXTURE2D_DESC desc{};
    u.page->texture->GetDesc(&desc);
    desc.Width = desc.Height = desc.MipLevels = desc.ArraySize = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Ref<ID3D11Texture2D> sample;
    if (FAILED(u.studio.device()->CreateTexture2D(&desc, nullptr, sample.put()))) return;
    u.lift();
    const D3D11_BOX box{x, y, 0, x + 1, y + 1, 1};
    auto *d = u.studio.immediate();
    d->CopySubresourceRegion(sample.get(), 0, 0, 0, 0, u.page->texture.get(), 0, &box);
    D3D11_MAPPED_SUBRESOURCE data{};
    if (SUCCEEDED(d->Map(sample.get(), 0, D3D11_MAP_READ, 0, &data))) {
        const auto *pixel = static_cast<const uint8_t *>(data.pData);
        const int color = (int(pixel[2]) << 16) | (int(pixel[1]) << 8) | pixel[0];
        d->Unmap(sample.get(), 0);
        setColor(u, color);
        notice(u, L"Color picked. Drag to paint.");
    }
    u.lower();
}

void CreatorRoom::drawStroke(Ui &u, const Stage &s) {
    // Fill gaps in a fast drag, including a final move and release between
    // frames. Pick every sample against the visible skin, never a flat path.
    const auto limit = CreatorDesign::markLimit - book.design().dabs.size();
    const double spacing = std::max(1.2, brush.radius * s.hit.pose.span * .47);
    vector<BrushMark> marks;
    const auto point = [&](Spot p) {
        if (marks.size() >= limit) return;
        SCPaintHit hit{};
        if (!s.pick(p, hit)) return;
        auto m = brush;
        m.move(hit);
        marks.push_back(m);
    };
    if (u.in.pressed & SCPrimary) {
        point(down);
        if (marks.empty() && limit) notice(u, L"Paint on the fur. Eyes, nose and paw pads stay clear.");
        continuity = true;
    } else {
        const auto move = [&](Spot to, bool last) {
            if (!s.area.has(to) || s.mini.has(to)) {
                continuity = false;
                previous = to;
                return;
            }
            if (!continuity) {
                point(to);
                previous = to;
                continuity = true;
                return;
            }
            const double length = distance(previous, to);
            if (length < spacing && (!last || length < .35)) return;
            const int steps = std::clamp(int(std::ceil(length / spacing)), 1, 160);
            for (int j = 1; j <= steps && marks.size() < limit; ++j) {
                const double f = double(j) / steps;
                point({previous.x + (to.x - previous.x) * f, previous.y + (to.y - previous.y) * f});
            }
            previous = to;
        };
        for (auto p : u.path) move(p, false);
        move(u.in.at, (u.in.released & SCPrimary) != 0);
    }
    if (!marks.empty() && book.mark(marks, s.hit.topology)) {
        message.clear();
        u.again();
    }
    if (book.design().dabs.size() == CreatorDesign::markLimit)
        notice(u, L"Paint limit reached. Clear a layer or undo a stroke.");
}

void CreatorRoom::paintDrag(Ui &u, const Stage &s) {
    if (mismatch()) return;
    const bool here = u.over(s.area) && !s.mini.has(u.in.at);
    const bool pressed = here && (u.in.pressed & SCPrimary);
    if (pressed && tool == Sample) {
        pickup(u, s);
        return;
    }
    const double unit = s.hit.pose.span;
    const auto project = [&](const BrushMark &m, Spot &at) {
        SCPoint q{};
        if (!sc_paint_project(s.hit.surface, &s.hit.pose, m.hit(), &q)) return false;
        at = s.at(q);
        return s.area.has(at) && !s.mini.has(at);
    };
    if (pressed && drag == Drag::None) {
        if (brush.shape) {
            if (book.stamping() < 0) {
                // Select a stamp on this layer only when its anchor is on
                // the visible side of the body. Never move a hidden stamp.
                const auto &marks = book.design().dabs;
                for (int i = int(marks.size()) - 1; i >= 0; --i) {
                    const auto &m = marks[i];
                    Spot at;
                    if (!m.shape || m.erase || m.layer != book.layer() || !project(m, at) ||
                        distance(at, down) > std::max(8., m.radius * unit * .7)) continue;
                    SCPaintHit visible{};
                    if (s.pick(at, visible) && visible.triangle == m.triangle) {
                        pickStamp(i);
                        u.again();
                        break;
                    }
                }
            }
            drag = Drag::Stamp;
        } else {
            book.begin();
            drag = Drag::Stroke;
        }
    }
    if (drag == Drag::Stroke) drawStroke(u, s);
    SCPaintHit h{};
    const bool onFur = here && s.pick(u.in.at, h);
    if (drag == Drag::Stamp && (pressed || distance(previous, u.in.at) > .25)) {
        if (onFur) {
            if (pressed && book.stamping() >= 0) {
                Spot at;
                if (project(book.design().dabs[book.stamping()], at) && distance(at, down) < brush.radius * unit * .7)
                    previous = down;
                else brush.move(h);
            } else brush.move(h);
            if (!book.setStamp(brush, s.hit.topology)) notice(u, L"Clear a layer to make room for this stamp.");
            else message.clear();
            previous = u.in.at;
            u.again();
        } else if (pressed) notice(u, L"Place the stamp on the coat.");
    }
    if (book.stamping() >= 0) {
        Spot at;
        if (project(book.design().dabs[book.stamping()], at))
            u.dashes(at, std::max(7., brush.radius * unit + 4), u.look.strong(.8), 1.65, 4, 4);
    }
    if (!onFur || drag == Drag::Turn || drag == Drag::Pan) return;
    const double r = tool == Sample ? 7. : std::clamp(brush.radius * unit, 3., 200.);
    const auto at = u.in.at;
    u.ring(at, r + 1, with(Look::soot, .85), 2.6);
    u.ring(at, r, with(white, .96), 1.2);
    if (tool != Erase && tool != Sample) u.disc(at, std::min(3., r * .6), with(tone(brush.color), .73));
    if (brush.mirror && tool != Sample) {
        SCPoint other{};
        if (sc_paint_mirror(s.hit.surface, &s.hit.pose, h, &other)) {
            const auto ghost = s.at(other);
            if (s.area.has(ghost) && !s.mini.has(ghost)) {
                u.disc(ghost, r, with(tone(brush.color), .22));
                u.dashes(ghost, r + .6, with(Look::soot, .86), 2.75, 4, 3);
                u.dashes(ghost, r, with(white, .96), 1.35, 4, 3);
            }
        }
    }
}
} // namespace win
