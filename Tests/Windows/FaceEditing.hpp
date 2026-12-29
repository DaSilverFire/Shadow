#pragma once
void faceEditing(Studio &s, const fs::path &creator, const fs::path &out) {
    scope = "face editor";
    const auto src = creator / L"Faces/Solstice.shadowpet";
    const auto original = exchange::read(src.wstring(), SCSpeciesCat);
    const auto &finish = original.profile.finish;
    const auto dir = out / "Drawing";
    Finish interrupted;
    {
        FaceTrial t(s, dir, {1160, 846}, false);
        t.start(src, 1);
        const auto base = t.art();
        expect(base.kind(0) == -1 && base.kind(1) == 3 && base.kind(2) == -1, "mixed sample");
        t.shot(L"01-start");
        t.style(0);
        expect(t.art().kind(0) == 0 && t.art().frames[0] == base.frames[0], "switching off preserves strokes");
        t.style(1);
        for (int i = 0; i < 3; ++i) {
            t.tap(Ui::choiceKey(id("art shape"), i));
            expect(t.art().kind(0) == i + 1, "three mesh shapes");
        }
        t.tap(Ui::choiceKey(id("work colors"), 3));
        t.tap(Ui::choiceKey(id("art iris"), 1));
        t.tap(Ui::choiceKey(id("work colors"), 6));
        expect(t.art().tints[0] == 0xf78551 && t.art().tints[1] == 0x4bb39c, "independent iris colors");
        t.shot(L"02-tints");
        t.tap(id("art original color"));
        expect(t.art().tints[0] && !t.art().tints[1], "restore only one original iris");
        t.style(2);
        expect(t.art().frames[0] == base.frames[0], "switch to Draw restores original animation");
        t.click(id("work reset"));
        t.click(id("face reset no"));
        expect(t.art().frames[0] == base.frames[0], "cancel feature reset");
        t.click(id("work reset"));
        t.click(id("face reset yes"));
        expect(t.art().active() && t.art().kind(0) == 0 && t.art().frames[0].empty() &&
               t.art().kind(1) == 3 && t.art().kind(2) == -1 &&
               t.art().frames[2] == base.frames[2], "feature reset only");
        t.press('Z', true);
        expect(t.art().frames[0] == base.frames[0], "reset undo");

        scope = "ink and gesture history";
        const auto board = t.find(id("face paper")).box;
        const auto point = [&](double x, double y) { return Spot{board.x + x * board.w, board.y + y * board.h}; };
        const auto start = point(.14, .19), middle = point(.24, .1), end = point(.36, .22);
        t.ui.feed({Event::Down, start, SCPrimary});
        t.frame();
        t.ui.feed({Event::Move, middle});
        t.frame();
        const auto unfinished = t.art();
        expect(unfinished.frames[0][0].lines().size() == base.frames[0][0].lines().size() + 2,
               "mirrored ink during drag");
        t.press('Z', true);
        t.ui.feed({Event::Move, end});
        t.ui.feed({Event::Up, end, SCPrimary});
        t.steady();
        expect(t.art().frames[0] == base.frames[0], "undo ignores stale movement and release");
        t.press('Y', true);
        expect(t.art() == unfinished, "redo recovers exactly the interrupted partial stroke");
        t.press('Z', true);
        t.ui.feed({Event::Down, start, SCPrimary});
        for (int i = 1; i <= 15; ++i)
            t.ui.feed({Event::Move, point(.14 + i * .014, .19 - .08 * std::sin(i * .209))});
        t.ui.feed({Event::Up, end, SCPrimary});
        t.frame();
        t.frame();
        t.frame();
        auto drawn = t.art();
        const auto &lines = drawn.frames[0][0].lines();
        expect(lines.size() == base.frames[0][0].lines().size() + 2 &&
               lines[lines.size() - 2].reflected() == lines.back() && lines.back().points.size() == 17,
               "all pen samples and exact reflection as one action");
        t.shot(L"03-mirror");
        t.tap(id("ink mirror"));
        t.tap(id("ink erase"));
        t.drag(start, middle);
        expect(t.art().frames[0][0].lines().size() == lines.size() + 1 &&
               t.art().frames[0][0].lines().back().erase, "single eraser");
        t.press('Z', true);
        expect(t.art() == drawn, "restore erased artwork");
        t.tap(id("ink brush"));
        t.tap(id("ink enlarge"));
        t.shot(L"04-expanded");
        const auto large = t.find(id("face paper", 1)).box;
        expect(large.w > board.w * 1.3, "expanded drawing area");
        t.click(id("ink mirror", 1));
        t.aim(id("ink width", 1), VK_RIGHT);
        t.aim(id("ink opacity", 1), VK_LEFT);
        t.tap(Ui::choiceKey(id("work colors"), 5));
        t.drag({large.x + .15 * large.w, large.y + .6 * large.h}, {large.x + .22 * large.w, large.y + .7 * large.h});
        const auto enlarged = t.art();
        const auto &added = enlarged.frames[0][0].lines().back();
        expect(added.color == 0xb698eb && std::abs(added.width - .075) < .00001 &&
               std::abs(added.opacity - .99) < .00001 && !added.erase,
               "large pad width, color and opacity");
        t.click(id("ink big undo"));
        expect(t.art() == drawn, "undo in expanded pad");
        t.click(id("ink big redo"));
        expect(t.art() == enlarged, "redo in expanded pad");
        t.click(id("done"));
        t.steady();

        scope = "timeline and automatic motion";
        t.chooseTrack(SCExpressionBlink);
        expect(t.maybe(id("copy rest")), "no manual blink yet");
        t.shot(L"05-automatic");
        t.tap(id("copy rest"));
        expect(t.art().frames[0].back().track == SCExpressionBlink &&
               t.art().frames[0].back().lines() == enlarged.frames[0][0].lines(), "copy rest into blink");
        t.tap(id("ink new"));
        expect(t.art().frames[0].back().lines().empty(), "add blank frame");
        t.tap(id("ink trace"));
        t.shot(L"06-trace");
        t.aim(id("ink duration"), VK_RIGHT);
        expect(t.art().frames[0].back().ticks == 11, "duration keyboard edit");
        t.tap(id("ink earlier"));
        expect(t.art().frames[0].back().ticks == 10, "reorder earlier within a track");
        t.tap(id("ink later"));
        expect(t.art().frames[0].back().ticks == 11, "reorder later within a track");
        t.tap(id("ink loop"));
        t.frame(.1);
        t.frame(.1);
        t.frame(.1);
        t.tap(id("ink loop"));
        t.tap(id("ink automatic"));
        expect(t.art().frames[0] == enlarged.frames[0] && t.maybe(id("copy rest")),
               "automatic reset removes just the override");
        t.tap(id("ink action"));
        t.click(id("face action search"));
        t.write(L"walk");
        t.shot(L"07-search");
        t.tap(id("face choose track", SCWalk + 5));
        t.tap(id("blank action"));
        expect(t.art().frames[0].back().track == SCWalk, "movement-specific action");
        t.tap(id("ink delete"));
        expect(t.art().frames[0] == enlarged.frames[0], "last move frame returns to fallback");
        t.feature(2);
        t.chooseTrack(SCExpressionCall);
        t.tap(id("ink frame", 3));
        t.shot(L"08-voice");
        const auto prior = t.art().frames[2].size();
        t.tap(id("ink copy"));
        expect(t.art().frames[2].size() == prior + 1, "duplicate timed frame");
        t.tap(id("ink clear"));
        expect(t.art().frames[2][5].lines().empty(), "clear one frame");
        t.press('Z', true);
        t.tap(id("ink perform"));
        for (int i = 0; i < 9; ++i) t.frame(.07);
        t.shot(L"09-performing");
        t.tap(id("ink perform"));
        t.feature(1);
        t.style(2);
        t.tap(id("ink enlarge"));
        t.shot(L"10-nose");
        t.click(id("done"));
        t.style(1);
        t.tap(Ui::choiceKey(id("art shape"), 2));
        t.tap(Ui::choiceKey(id("work colors"), 4));
        const auto current = t.pages.portable();
        interrupted = current.profile.finish;
        expect(interrupted.creator->parts == finish.creator->parts &&
               interrupted.creator->dabs == finish.creator->dabs &&
               interrupted.creator->face == finish.creator->face && t.art().tints[2] == 0xe85271 &&
               !t.art().frames[1].empty(), "paint, parts, sculpt, hidden drawings and new tint retained");
        exchange::write((out / L"Animation.shadowpet").wstring(), current.profile, {});
        expect(exchange::read((out / L"Animation.shadowpet").wstring(), SCSpeciesCat).profile == current.profile,
               "exact editor animation export");
        t.frame(.6);
        expect(t.prefs.profile() == Profile{}, "editing never touches active profile");
    }
    scope = "face draft recovery";
    {
        FaceTrial t(s, dir, {962, 714}, true, 1.25);
        t.start(src, 1);
        t.tap(id("work yes"));
        expect(t.finish() == interrupted, "all frames survive interruption");
        t.click(id("work copy"));
        t.click(id("work yes"));
        expect(!t.pages.isCustomizing() && t.prefs.made().size() == 1 &&
               t.prefs.profile().finish == interrupted, "save independent face design");
        t.shot(L"11-saved");
        t.pages.customize();
        t.frame();
        t.sheet(L"Colors");
        t.tap(id("open creator", 0));
        const Spot at{338, 292};
        const auto before = t.finish();
        t.ui.feed({Event::Down, at, SCPrimary});
        t.frame();
        t.ui.feed({Event::Move, at + Spot{8, -6}});
        t.frame();
        const auto pending = t.finish();
        expect(pending != before, "active paint stroke");
        t.press('Z', true);
        t.ui.feed({Event::Move, at + Spot{14, -7}});
        t.ui.feed({Event::Up, at + Spot{24, -4}, SCPrimary});
        t.steady();
        expect(t.finish() == before, "paint drag undo ignores stale input");
        t.press('Y', true);
        expect(t.finish() == pending, "paint redo restores only the accepted samples");
    }
    scope = "start from stock Shadow";
    {
        FaceTrial t(s, out / "New", {1000, 730}, true);
        t.frame();
        t.pages.customize();
        t.steady();
        t.sheet(L"Shape");
        t.click(id("open creator", 1));
        const auto before = t.finish();
        t.click(Ui::choiceKey(id("face workspace"), 1));
        t.style(2);
        expect(t.art().kind(0) == -1 && t.art().frames[0].size() == 1, "new eye sketch");
        const auto sketch = t.art();
        t.tap(id("ink enlarge"));
        t.tap(id("work color well"));
        t.press(VK_ESCAPE);
        t.steady();
        expect(t.maybe(id("face paper", 1)) && t.art() == sketch, "leave the color mixer in the expanded pad");
        t.click(id("done"));
        t.steady();
        t.shot(L"sketch");
        t.click(id("work motion"));
        t.click(id("work act", 5));
        t.shot(L"blink");
        t.click(id("work edit"));
        t.press('Z', true);
        expect(t.finish() == before, "undo on stock leaves no version 3 fields");
        t.press('Y', true);
        expect(t.art() == sketch, "redo starter drawing");
        t.feature(2);
        t.style(1);
        t.tap(Ui::choiceKey(id("art shape"), 2));
        expect(t.art().kind(2) == 3 && t.art().kind(0) == -1 && !t.art().kind(1), "mix all three styles");
        t.click(id("work apply"));
        const auto copy = t.pages.portable();
        expect(copy.profile.finish.creator->expressions.style[2] == 3 && t.prefs.profile() == Profile{},
               "applying a new expression stays in Customize");
    }
    std::puts("PASS mirrored pen, trace, erase, two canvases with interrupted undo/redo, frame order, manual actions, automatic restore, copy, recovery and a new mixed design");
}
