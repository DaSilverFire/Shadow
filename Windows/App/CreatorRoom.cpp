#include "CreatorRoom.hpp"
#include "FaceDesk.hpp"
#include "CreatorControls.hpp"
#include "MakerList.hpp"

namespace win {
using namespace workshop;

CreatorRoom::CreatorRoom(CatRef pet, Profile p, const wstring &id, const wstring &directory, Tab tab,
                         const wstring &suggested, SavedPalette *swatches)
    : source(std::move(pet)), current(source), draft(std::move(p)), book(draft.finish), proposed(suggested),
      palette(swatches ? swatches : &localPalette) {
    if (!source || source->imported || draft.fit) throw std::runtime_error("Select a built-in pet to use Creator.");
    draft.base = source->name;
    draft.face.clear();
    topology = sc_paint_topology(source->model);
    if (!topology) throw std::runtime_error("This pet has no editable surface.");
    brush.radius = savedBrush;
    brush.color = 0xffe9ba;
    editor = std::make_unique<FaceDesk>(*this);
    const auto &detail = book.design().detail;
    if (detail.faceStyle() || detail.ears() || detail.furStyle()) {
        detailing = true;
        editor->designing = false;
        detailPage = detail.eyeL || detail.eyeR || detail.pupil ? DetailTab::Eyes :
                     detail.brow || detail.lash ? DetailTab::Brows : detail.ears() ? DetailTab::Ears :
                     detail.hair ? DetailTab::Hair : DetailTab::Fur;
        if (detail.eyeL != detail.eyeR) eyeSide = 1;
        if (detail.earL != detail.earR || detail.lengthL != detail.lengthR || detail.tiltL != detail.tiltR)
            earSide = 1;
    }
    choose(tab);
    try {
        store = std::make_shared<CreatorStore>(directory, id, source->name);
        if (store->hasDraft()) {
            auto saved = store->read();
            if (saved.mesh || saved.profile.base != source->name)
                throw std::runtime_error("The saved draft uses a different pet.");
            if (saved.profile.finish != draft.finish) {
                restore = std::move(saved.profile);
                menu = Menu::Restore;
            }
        }
    } catch (const std::exception &) { blocked = true; }
    try {
        if (store) drawer = store->drawer();
        else drawerError = true;
    } catch (const std::exception &) { drawerError = true; }
}
CreatorRoom::~CreatorRoom() {
    if (!keepDraft && !restore && observed != saved) saveProgress();
}
void CreatorRoom::saveProgress() {
    saveAt = -1;
    if (!store || blocked || restore) return;
    try {
        if (book.touched()) {
            auto copy = draft;
            copy.finish = book.finish();
            store->save(copy);
        } else store->discard();
        saved = book.revision;
    } catch (const std::exception &) { blocked = true; }
}
void CreatorRoom::autosave(Ui &u) {
    if (blocked || !store || restore) return;
    if (book.revision != observed) {
        observed = book.revision;
        saveAt = u.now + .42;
        u.again();
    }
    if (saveAt < 0) return;
    if (u.now < saveAt) u.again(saveAt - u.now);
    else if (drag != Drag::None || u.in.held) u.again(.08);
    else saveProgress();
}
void CreatorRoom::notice(Ui &u, wstring text) {
    message = std::move(text);
    noticeUntil = u.now + 3;
    u.again();
}
void CreatorRoom::open(Ui &u, Menu sheet) {
    menu = sheet;
    drag = Drag::None;
    // A scroll list may still be using its range of controls. Transfer
    // focus only after the list has finished clipping and registering them.
    u.enabled = false;
    u.again();
}
void CreatorRoom::choose(Tab page) {
    editor->history();
    book.end();
    compare = moving = playing = fullLook = false;
    camera = Camera::Edit;
    drag = Drag::None;
    mode = page;
    view = 0;
    pan = {};
    yaw = 0;
    zoom = mode == Face ? (source->longEars() ? 1.32 : 1.52) : 1.;
    if (mode == Wearables) chooseMount(book.mount());
    message.clear();
}
void CreatorRoom::chooseMount(int mount) {
    book.chooseMount(mount);
    placing = !book.decal();
    if (book.decal()) editDecal(book.selectedDecal());
    view = 0;
    pan = {};
    yaw = mount == SCWearBackpack ? -2.70 : mount == SCWearCollar ? -.63 : 0.;
    zoom = 1.;
}
void CreatorRoom::chooseCamera(int i) {
    view = i;
    camera = Camera::Edit;
    yaw = i == 1 ? -BrushMark::pi / 2. : i == 2 ? BrushMark::pi : 0;
    zoom = mode == Face && i < 2 ? (source->longEars() ? 1.32 : 1.52) : 1.;
    pan = {};
    drag = Drag::None;
}
void CreatorRoom::history(Ui &u, bool redo) {
    if (redo && !book.canRedo()) return;
    if (!redo && !book.canUndo()) return;
    editor->history();
    book.undo(redo);
    // An interrupted slider still owns the pointer until release. Drop that
    // capture now so a queued mouse-up cannot apply the value a second time.
    if (u.in.held) u.forget();
    if (paintingItem()) {
        placing = !book.decal();
        if (book.decal()) editDecal(book.selectedDecal());
    }
    drag = Drag::None;
    compare = moving = playing = false;
    message.clear();
    u.again();
}
void CreatorRoom::reset(Ui &u) {
    if (mode == Paint) {
        if (book.stamping() >= 0) book.removeStamp();
        else if (!book.design().dabs.empty()) open(u, Menu::Clear);
    } else if (mode == Face) {
        if (detailing) { resetDetail(u); return; }
        if (editor->active()) { editor->confirmReset(u); return; }
        auto d = book.design();
        auto &f = d.face;
        if (feature == Eyes) f[FacePlan::Spacing] = f[FacePlan::Scale] = f[FacePlan::Height] = 0;
        if (feature == Ears) f[FacePlan::Spread] = f[FacePlan::Tilt] = 0;
        if (feature == Muzzle) f[FacePlan::Width] = f[FacePlan::Length] = 0;
        if (feature == Nose) f[FacePlan::Nose] = 0;
        if (feature == Cheeks) f[FacePlan::Cheeks] = 0;
        book.change(std::move(d));
    } else if (accessory == AccessoryTab::Motion) {
        auto d = book.design();
        d.detail.bounce = 0;
        book.change(std::move(d));
    } else if (paintingItem()) {
        decalSize = 100;
        decalColor = 0xf8bc39;
        if (!placing && book.decal())
            book.replaceDecal({book.mount(), decalTool, 0, 0, decalSize, decalColor});
    } else if (const auto *p = book.part()) book.replacePart(CreatorBook::newPart(p->mount, p->shape));
    u.again();
}
void CreatorRoom::add(Ui &u, vector<WearPart> pieces, bool swap, bool confirmed,
                      std::optional<vector<EnamelMark>> paint) {
    if (pieces.empty()) return;
    const int mount = pieces.front().mount;
    if (swap && !confirmed && (book.design().has(mount) ||
        std::any_of(book.design().detail.decals.begin(), book.design().detail.decals.end(),
                    [=](const auto &m) { return m.mount == mount; }))) {
        requested = std::move(pieces);
        requestedPaint = std::move(paint);
        replace = true;
        open(u, Menu::Replace);
        return;
    }
    switch (book.add(pieces, swap, confirmed, paint)) {
    case CreatorBook::Fit::Conflict:
        requested = std::move(pieces);
        requestedPaint = std::move(paint);
        replace = swap;
        open(u, Menu::Conflict);
        return;
    case CreatorBook::Fit::Full:
        notice(u, L"Each pet can wear 24 parts and 32 paint marks. Remove one to make room.");
        break;
    case CreatorBook::Fit::Invalid:
        notice(u, L"That spot already has a base. Select it to make changes.");
        break;
    case CreatorBook::Fit::Ready:
        if (swap) chooseMount(mount);
        message.clear();
        u.again();
        break;
    }
}

CreatorRoom::Result CreatorRoom::draw(Ui &u, House &house, Box all, vector<Box> &top, double desktopSize) {
    const auto outer = u.look;
    const auto initialMenu = menu;
    u.keepPath = true;
    u.enabled = menu == Menu::None;
    const bool compact = all.w < 912;
    const double pad = compact ? 12. : 18.;
    const double width = std::min(all.w - 2 * pad, 1230.), height = std::min(840., all.h - 56 - pad);
    const double side = std::floor(std::clamp(width * .395, 326., 424.));
    const double gap = compact ? 11 : 16;
    const Box content{(all.w - width) / 2, 56 + (all.h - 56 - pad - height) * .5, width, height};
    const Box panel{content.right() - side, content.y, side, height};
    const Box field{content.x, content.y, width - side - gap, height};
    Result result = Editing;

    // Keep the actual caption buttons and a draggable strip free.
    top.clear();
    auto x = pad;
    const auto action = [&](const char *key, const wchar_t *text, double w, Icon icon, bool selected,
                            bool enabled, const wchar_t *hint) {
        Box b{x, 10, w, 35};
        top.push_back(b);
        x += w + 5;
        return button(u, id(key), b, text, icon, selected, enabled, hint);
    };
    if (u.enabled && u.in.key == VK_SPACE && field.has(u.in.at)) u.in.key = 0;
    const bool escape = u.enabled && u.take(VK_ESCAPE);
    if (action("work back", compact ? L"" : L"Customize", compact ? 36 : 117, Icon::Previous, false, true,
               L"Return to Customize") || escape) {
        if (editor->drawing()) editor->cancelInk();
        else if (compare || moving) compare = playing = moving = false;
        else if (book.stamping() >= 0 || drag != Drag::None) {
            book.cancel();
            drag = Drag::None;
        } else if (book.touched()) open(u, Menu::Leave);
        else result = Cancel;
        u.again();
    }
    x += 4;
    const bool redoKey = u.enabled && (u.take('Y', true) || (u.in.shift && u.take('Z', true)));
    const bool undoKey = u.enabled && u.take('Z', true);
    if (action("work undo", L"", 36, Icon::Undo, false, book.canUndo(), L"Undo (Ctrl+Z)") || undoKey)
        history(u, false);
    if (action("work redo", L"", 36, Icon::Redo, false, book.canRedo(), L"Redo (Ctrl+Y)") || redoKey)
        history(u, true);
    if (action("work compare", compare ? L"After" : L"Before", compact ? 70 : 88, Icon::None, compare, true,
               L"Compare with the original at this angle")) {
        compare = !compare;
        u.again();
    }
    if (action("work reset", compact ? L"Reset" : L"Reset selected", compact ? 63 : 122, Icon::None,
               false, !compare && !moving, L"Reset the active layer, feature or part")) reset(u);
    const double end = all.w - 3 * Pages::buttonWide - 12;
    x = end - (compact ? 243 : 280);
    if (action("work export", L"", 36, Icon::Export, false, true, L"Export .shadowpet (Ctrl+S)"))
        house.petFile(true);
    if (action("work copy", L"Save a copy", compact ? 113 : 137, compact ? Icon::None : Icon::Copy,
               false, true, L"Create a new pet and leave the current one unchanged")) open(u, Menu::Name);
    if (action("work apply", L"Apply", compact ? 84 : 97, Icon::Check, true, true,
               L"Return these edits to Customize")) result = Apply;

    editor->tick(u);
    canvas(u, field, desktopSize);
    u.look = outer;
    u.fill(panel, u.look.card(), 23);
    u.look = outer.onCard();
    const Box tabs{panel.x + 12, panel.y + 12, panel.w - 24, 42};
    const int chosen = u.segments(id("work pages"), tabs, {L"Paint", L"Face", L"Accessories"}, int(mode));
    if (chosen != int(mode) && chosen >= 0) {
        choose(Tab(chosen));
        u.again();
    }
    const Box body{panel.x + 14, tabs.bottom() + 9, panel.w - 21, panel.bottom() - tabs.bottom() - 19};
    if (moving) motion(u, body.in(4, 1));
    else {
        const bool active = u.enabled;
        u.enabled = active && !compare;
        tools(u, body);
        u.enabled = active;
    }
    u.look = outer;
    if (menu != Menu::None) {
        if (initialMenu != menu) u.forget();
        else u.isolate();
        const auto shownMenu = menu;
        u.enabled = true;
        const auto choice = dialog(u, all, house);
        if (shownMenu != menu) u.forget();
        if (choice != Editing) result = choice;
    }
    if (!u.in.held && drag == Drag::None && book.stamping() < 0 && menu != Menu::Color)
        book.end();
    autosave(u);
    u.enabled = true;
    u.look = outer;
    u.level = 0;
    if (result != Editing) {
        keepDraft = true;
        if (result == Apply || result == SaveCopy) {
            book.end();
            if (book.touched()) saveProgress();
        } else if (!blocked && !restore && store) {
            try { store->discard(); } catch (const std::exception &e) { house.issue(wide(e.what())); }
        }
        u.keepPath = false;
        u.studio.releaseContact();
        u.again();
    }
    return result;
}

void CreatorRoom::tools(Ui &u, Box box) {
    if (mode == Face) {
        const auto selected = u.segments(id("face workspace"), {box.x, box.y, box.w - 7, 36},
                                         {L"Sculpt", L"3D & drawn", L"Details"},
                                         detailing ? 2 : editor->active() ? 1 : 0);
        if (selected >= 0 && selected != (detailing ? 2 : editor->active() ? 1 : 0)) {
            detailing = selected == 2;
            editor->show(u, selected == 1);
            u.jump(id("detail list"), 0);
        }
        box.y += 43;
        box.h -= 43;
        if (detailing) { detailTools(u, box); return; }
        if (editor->active()) { editor->controls(u, box); return; }
    }
    if (mode == Wearables) { wearPages(u, box); return; }
    const Id key = id("work list", mode);
    MakerList list(u, key, lastFocus, box, listSize[mode]);
    const Box b = list.content();
    const double bottom = mode == Paint ? paintTools(u, b) : faceTools(u, b);
    list.end();
    const double height = std::ceil(bottom - b.y + 9.);
    if (height != listSize[mode]) {
        listSize[mode] = height;
        u.again();
    }
}
} // namespace win
