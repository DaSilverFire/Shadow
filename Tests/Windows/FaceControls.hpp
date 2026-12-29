#pragma once
// Pass input directly to the same pages that run in the Windows preview.
struct FaceTrial : Trial {
    using Trial::Trial;
    void reveal(Id key) {
        if (const auto *v = maybe(key); v && v->box.h >= 24) return;
        ui.focusKey(key);
        frame();
        frame(.1);
        frame(.1);
    }
    void tap(Id key) { reveal(key); click(key); }
    void feature(int n) { click(Ui::choiceKey(id("art feature"), n)); }
    void style(int n) { click(id("art mode", n)); }
    void chooseTrack(int which) {
        tap(id("ink action"));
        tap(id("face choose track", which + 5));
    }
    void write(const wstring &text) {
        for (wchar_t letter : text) {
            Event e{Event::Letter};
            e.key = UINT(letter);
            ui.feed(e);
            frame();
        }
    }
    void aim(Id key, UINT dir) {
        ui.focusKey(key);
        press(dir);
        frame();
    }
    FaceArt art() const { return finish().creator->expressions; }
    void steady() { frame(); frame(); }
};

void faceLayouts(Studio &s, const fs::path &creator, const fs::path &out) {
    int i = 0;
    for (const auto *name : {L"Solstice", L"Truffle", L"Sorbet", L"Solstice"}) {
        scope = narrow(name) + " face layout";
        const Size size[] = {{1152, 760}, {924, 586}, {856, 541}, {762, 500}};
        const double scale[]{1, 1.25, 1.5, 1};
        const auto file = creator / L"Faces" / (wstring(name) + L".shadowpet");
        FaceTrial t(s, out / (wstring(name) + std::to_wstring(i)), size[i], i % 2 == 1, scale[i]);
        const auto original = exchange::read(file.wstring(), SCSpeciesCat).profile;
        t.start(file, 1);
        t.shot(L"main");
        for (int c = 0; c < 3; ++c) {
            t.feature(c);
            t.shot(wstring(L"part-") + std::to_wstring(c));
        }
        if (i != 1) {
            t.tap(id("ink action"));
            t.shot(L"actions");
            t.click(id("face choose track", (i == 2 ? SCExpressionJoy : SCExpressionCall) + 5));
            t.shot(L"timeline");
            t.tap(id("ink enlarge"));
            t.shot(L"large");
            t.click(id("done"));
            t.press(VK_END);
            t.shot(L"controls");
        }
        t.click(id("work motion"));
        t.click(id("work act", 5));
        t.shot(L"blink");
        t.click(id("work act", 6));
        t.shot(L"call");
        t.click(id("work edit"));
        t.click(id("work apply"));
        expect(t.pages.portable().profile == original, "inspecting frames preserves the file");
        std::printf("PASS %s at %d x %d, %d%%, %s\n", scope.c_str(), size[i].wide, size[i].high,
                    int(100 * scale[i]), i % 2 ? "night" : "day");
        ++i;
    }
}
