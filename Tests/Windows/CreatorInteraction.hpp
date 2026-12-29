#pragma once
// Included by CreatorTools.cpp. Test the actual application pages and
// keyboard/pointer routes. No controller, shell, dialogs or OS input.
double spanAtForTest(const Cat &cat) {
    SCPortrait pose{};
    sc_model_portrait(cat.motion(), SCIdle, .085, 0, 500, &pose);
    return pose.span;
}
void interaction(Studio &s, const fs::path &creator, const fs::path &out) {
    constexpr Size wh{1152, 800};
    const auto recipe = workshop(creator, L"Eclipse");
    const auto ref = exchange::read(recipe.wstring(), SCSpeciesCat);
    const auto original = ref.profile.finish;
    const auto steps = original.creator->dabs.size();
    expect(steps > 0 && !original.creator->parts.empty(), "sample has a mark and wearable");
    const auto dir = out / "UI";
    scope = "editing stroke";
    Finish recover;
    {
        Trial t(s, dir, wh, false);
        t.start(recipe, 0);
        expect(t.finish() == original, "open all saved properties");
        const auto before = t.prefs.profile();
        t.shot(L"01-open");
        // Reconstruct the visible portrait at this size, independently of
        // the pointer handler. Target a point just below the moon.
        SCPortrait p{};
        sc_model_portrait(ref.pet->motion(), SCIdle, .085, 0, 500, &p);
        const double side = .995 * 500;
        const double span = side * .238;
        sc_model_portrait(ref.pet->motion(), SCIdle, .085, 0, 500 * span / p.span, &p);
        Studio::Contact hit{};
        expect(s.contact(*ref.pet, p, true, hit), "independent picker");
        SCPoint q{};
        expect(sc_paint_project(hit.surface, &hit.pose, original.creator->dabs.front().hit(), &q),
               "project actual sample seed");
        const Spot at{439. + q.x, 105. + .5 * 599. + .288 * side + q.y};
        std::printf("Projection %.2f %.2f span %.3f\n", at.x, at.y, span);
        const auto path = [&](int layer) {
            t.click(id("work layer", layer));
            t.click(id("work mirror"));
            t.click(Ui::choiceKey(id("work colors"), 3));
            t.ui.feed({Event::Down, at, SCPrimary});
            t.frame();
            for (int i = 1; i <= 9; ++i)
                t.ui.feed({Event::Move, at + Spot{double(i * 3), -i * 1.4}});
            t.ui.feed({Event::Up, at + Spot{31, -10}, SCPrimary});
            t.frame();
            t.frame();
        };
        path(3);
        const auto stroked = t.finish();
        expect(stroked.creator->dabs.size() >= steps + 4, "intermediate and final strokes included");
        const auto &last = stroked.creator->dabs.back();
        expect(last.mirror && last.layer == 3 && !last.erase && last.color == 0xf78551, "mirror and layer stored");
        t.shot(L"02-line");
        t.press('Z', true);
        expect(t.finish() == original, "one undo for the whole gesture");
        t.press('Y', true);
        expect(t.finish() == stroked, "redo exact gesture");
        t.click(id("work lower"));
        expect(t.finish().creator->dabs.back().layer == 2, "layer moved");
        t.click(id("work raise"));
        expect(t.finish() == stroked, "layer moved back");
        t.click(id("work brush", 2));
        t.drag(at, at + Spot{15, -8});
        const auto erased = t.finish();
        expect(erased.creator->dabs.back().erase, "eraser stroke");
        t.click(id("work undo"));
        expect(t.finish() == stroked, "eraser undo restores exact paint");
        t.click(id("work clear"));
        t.click(id("work no"));
        expect(t.finish() == stroked, "cancel layer clear");
        t.click(id("work clear"));
        t.click(id("work yes"));
        expect(t.finish().creator->dabs.size() < stroked.creator->dabs.size(), "confirmed clear");
        t.press('Z', true);
        expect(t.finish() == stroked, "layer clear undo");
        t.click(id("work brush", 3));
        t.drag(at, at);
        t.drag(at, at + Spot{9, 3});
        expect(t.finish().creator->dabs.size() > stroked.creator->dabs.size() &&
                   t.finish().creator->dabs.back().color != 0xf78551, "pick color from private viewport");
        t.click(id("work undo"));
        t.click(id("work mirror"));
        t.click(id("work stamp", 1));
        t.drag(at, at + Spot{18, 1});
        expect(t.finish().creator->dabs.size() == stroked.creator->dabs.size() + 1, "place a stamp");
        t.ui.focusKey(id("work radius"));
        t.press(VK_RIGHT);
        t.ui.focusKey(id("work angle"));
        t.press(VK_RIGHT);
        t.click(Ui::choiceKey(id("work colors"), 4));
        const auto stamped = t.finish();
        const auto &mark = stamped.creator->dabs.back();
        expect(mark.angle > 0 && !mark.mirror && mark.shape == 2 && mark.color == 0xe85271 &&
                   mark.radius > .19, "adjust the same stamp");
        t.shot(L"03-stamp");
        t.click(id("work stamp cancel"));
        expect(t.finish() == stroked, "cancel removes entire uncommitted stamp");
        t.drag(at, at + Spot{18, 1});
        t.click(id("work stamp apply"));
        const auto placed = t.finish();
        t.click(id("work stamp edit"));
        t.drag(at + Spot{40, -7}, at + Spot{45, -9});
        expect(t.finish() != placed && t.finish().creator->dabs.size() == placed.creator->dabs.size(),
               "move stamp without extra marks");
        t.click(id("work stamp apply"));
        t.click(id("work undo"));
        expect(t.finish() == placed, "moving a saved stamp is one undo");
        t.click(id("work undo"));
        expect(t.finish() == stroked, "apply stamp is one undo");
        t.click(id("work compare"));
        t.drag(at, at + Spot{44, 1});
        t.click(id("work compare"));
        t.drag(at, at + Spot{185, 0}, true);
        expect(t.finish() == stroked, "compare and space drag never paint");
        t.click(id("work view", 0));
        t.ui.feed({Event::Wheel, at, 0, 1, -100});
        t.frame();
        t.frame(); // The toolbar precedes the wheel target and displays the new zoom on redraw.
        expect(t.find(id("work center")).name != L"100%", "wheel zoom");
        t.click(id("work center"));
        t.tab(1);

        scope = "face handles";
        // At front both eye buttons follow the head from the exact drawing.
        const auto anchor = [&](int sideIndex) {
            auto tip = hit.points.eyes[sideIndex];
            return Spot{439. + tip.x, 105. + .5 * 599. + .02 * side - p.head.y + tip.y};
        };
        sc_model_portrait(ref.pet->motion(), SCIdle, .085, 0, 500 * span * 1.52 / spanAtForTest(*ref.pet), &p);
        expect(s.contact(*ref.pet, p, false, hit), "fit face anchors");
        const auto eye = anchor(0);
        t.drag(eye, eye + Spot{10, -7});
        const auto moved = t.finish();
        expect(moved.creator->face[FacePlan::Spacing] != stroked.creator->face[FacePlan::Spacing] &&
                   moved.creator->face[FacePlan::Height] != stroked.creator->face[FacePlan::Height], "paired eye drag");
        t.press('Z', true);
        expect(t.finish() == stroked, "face drag is one undo");
        const int group[] = {2, 3, 3, 4, 0, 0, 0, 1, 1};
        for (int i = 0; i < FacePlan::Count; ++i) {
            t.click(id("work feature", group[i]));
            const int was = t.finish().creator->face[i];
            t.ui.focusKey(id("work feature slider", i));
            t.press(VK_RIGHT);
            expect(t.finish().creator->face[i] == was + 1, "arrow moves the named feature by one");
        }
        t.shot(L"04-sculpt");
        const auto face = t.finish();
        t.click(id("work expression", 0));
        t.shot(L"05-blink");
        t.click(id("work edit"));
        t.click(id("work expression", 1));
        t.shot(L"06-call");
        t.click(id("work edit"));
        expect(t.finish() == face, "review poses are inert");

        scope = "accessories";
        t.tab(2);
        t.click(id("work shape", SCWearHeart));
        expect(t.finish().creator->parts.size() == face.creator->parts.size() + 1, "new heart charm");
        t.drag({440, 427}, {470, 415});
        const auto heart = t.finish();
        expect(heart.creator->parts.back().x > 0 && heart.creator->parts.back().y > 0, "place an accessory by dragging");
        t.click(id("work mirror part"));
        expect(t.finish().creator->parts.back().x == -heart.creator->parts.back().x, "mirror accessory");
        t.click(id("work part back"));
        expect(t.finish().creator->parts.back().x == heart.creator->parts.back().x, "layer backward");
        t.click(id("work part front"));
        t.click(id("work copy part"));
        expect(t.finish().creator->parts.size() == heart.creator->parts.size() + 2, "duplicate");
        t.click(id("work remove part"));
        for (int i = 0; i < 5; ++i) {
            t.ui.focusKey(id("work part slider", i));
            t.press(VK_RIGHT);
        }
        t.click(Ui::choiceKey(id("work colors"), 5));
        expect(t.finish().creator->parts.back().color == 0xb698eb, "one piece recolored");
        t.click(id("work save item"));
        t.shot(L"07-save");
        t.click(id("work yes"));
        const auto saved = t.finish();
        t.click(id("work remove part"));
        t.click(id("work drawer"));
        t.shot(L"08-drawer");
        t.click(id("drawer use", 0));
        t.click(id("work yes"));
        expect(t.finish() == saved, "drawer restore preserves every part");
        t.click(Ui::choiceKey(id("work mount"), 1));
        t.click(id("work shape", SCWearBase));
        t.shot(L"09-glasses");
        t.click(id("work motion"));
        for (int i = 0; i < 9; ++i) {
            t.click(id("work act", i));
            t.shot(L"10-check-" + std::to_wstring(i));
        }
        t.click(id("work edit"));
        t.click(id("work copy"));
        t.click(id("work no"));
        recover = t.finish();
        t.frame(.6);
        expect(t.prefs.profile() == before && t.prefs.made().empty(), "live pet unchanged before save");
        exchange::write((out / L"Edited.shadowpet").wstring(), t.pages.portable().profile, {});
        expect(exchange::read((out / L"Edited.shadowpet").wstring(), SCSpeciesCat).profile.finish == recover,
               "export keeps all editable layers, face and parts");
    }
    scope = "resume";
    {
        Trial t(s, dir, wh, true);
        t.start(recipe, 0);
        t.shot(L"11-recovery");
        t.click(id("work yes"));
        expect(t.finish() == recover, "resume after interrupted editing");
        t.click(id("work copy"));
        t.click(id("work yes"));
        expect(!t.pages.isCustomizing() && t.prefs.made().size() == 1 && t.prefs.profile().finish == recover,
               "save a copy");
        expect(t.prefs.profile(L"Shadow").finish.plain(), "original is untouched");
        t.shot(L"12-saved");
    }
    scope = "reuse";
    {
        Trial t(s, dir, wh, false);
        t.start(workshop(creator, L"Valentine"), 2);
        t.click(id("work drawer"));
        t.click(id("drawer use", 0));
        t.click(id("work yes"));
        expect(t.finish().creator->has(SCWearBackpack) && t.finish().creator->has(SCWearCollar) &&
               !t.finish().creator->has(SCWearGlasses), "drawer reused on another pet");
        t.shot(L"13-reuse");
        t.click(id("work back"));
        t.click(id("work yes"));
        expect(t.finish() == exchange::read(workshop(creator, L"Valentine").wstring(), SCSpeciesCat).profile.finish,
               "discard returns to untouched outer draft");
    }
    std::puts("PASS brush, eraser, picker, layers, stamps, 9 face sliders, drag, mirror, 9 motions, copy, reuse and recovery");
}
