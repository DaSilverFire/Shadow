// Draws moments of performances with the Windows renderer, into a PNG:
//   Draw.exe <cat file> <out.png> <columns> <side> <clip key>[@yaw]:from-to ...
// and dressed, if any of these stand between them: coat= eyes= other= beans= fabric= hatdye= clothdye=
// glassdye= backdye= markdye= with a colour such as 8c533e, wear= pattern= tag= hat= clothes= glasses=
// back= set= with the number or the name of one in Racks.hpp, in small letters and without spaces, and
// glint=shine|star|heart tip=tip|rings|fade glintdye= tipdye= design=shiba meme=geeble own=1 skip-speed
// ears=short|tall|tilted tail=slim|plume|brush face=round|narrow marks=socks|blaze|spots
#include "Encode.hpp"
using namespace win;

static const wchar_t *nameOf(const racks::Piece &p) { return p.name; }
static const wchar_t *nameOf(const wchar_t *p) { return p; }
/// By its number or its name.
template <class T, size_t n> uint32_t pick(const T (&all)[n], const wstring &how) {
    for (size_t i = 0; i < n; i++) {
        wstring name;
        for (const wchar_t *c = nameOf(all[i]); *c; c++)
            if (*c != L' ')
                name += wchar_t(towlower(*c));
        if (name == how || std::to_wstring(i) == how)
            return uint32_t(i);
    }
    std::printf("there is no %s\n", narrow(how).c_str());
    return 0;
}

int wmain(int argc, wchar_t **argv) {
    taking_notes = true;
    if (argc < 6)
        return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    double t = now();
    const auto studio = Studio::open();
    if (!studio) {
        std::puts("no studio");
        return 1;
    }
    std::printf("studio in %.0f ms, %s\n", 1000 * (now() - t), narrow(studio->chip()).c_str());
    CatFile file;
    file.path = argv[1];
    file.name = file.path.substr(file.path.find_last_of(L"\\/") + 1);
    file.name.resize(file.name.size() - 4);
    if (const auto *known = CatFile::named(file.name); known && known->name == file.name)
        file.dog = known->dog;
    for (const wchar_t *dog : {L"Biscuit", L"Bruno", L"Frankie", L"Koda", L"Pepper", L"Sunny"})
        file.dog |= file.name == dog;
    t = now();
    auto cat = file.open();
    if (!cat) {
        std::puts("no cat");
        return 1;
    }
    std::printf("cat in %.0f ms\n", 1000 * (now() - t));
    Finish finish;
    bool measure = true;
    vector<wstring> jobs;
    for (int i = 5; i < argc; i++) {
        const wstring w = argv[i], what = w.substr(0, w.find(L'=')), how = what.size() < w.size() ? w.substr(what.size() + 1) : L"";
        const uint32_t dye = uint32_t(wcstoul(how.c_str(), nullptr, 16));
        const auto one = [&](std::initializer_list<const wchar_t *> names) {
            return uint32_t(std::find(names.begin(), names.end(), how) - names.begin());
        };
        if (what == L"skip-speed") measure = false;
        else if (what == L"meme" && !how.empty()) {
            const auto *style = costume(how);
            if (!style || style->dog != cat->dog)
                return 2;
            finish.wearMeme(style);
        }
        else if (what == L"own") finish.ownMemeCoat = how == L"1";
        else if (what == L"design") {
            const auto *look = PetDesign::find(how);
            if (!look || look->base != cat->name)
                return 2;
            finish.selectLook(look);
        }
        else if (what == L"coat") finish.coat = dye;
        else if (what == L"eyes") finish.eyes = dye;
        else if (what == L"other") finish.otherEye = dye;
        else if (what == L"beans") finish.beans = dye;
        else if (what == L"fabric") finish.fabric = dye;
        else if (what == L"wear") finish.wear = Wear(pick(racks::wears, how));
        else if (what == L"pattern") finish.pattern = Pattern(pick(racks::patterns, how));
        else if (what == L"tag") finish.charm = Charm(pick(racks::charms, how));
        else if (what == L"hat") finish.hat = Hat(pick(racks::hats, how));
        else if (what == L"clothes") finish.clothes = Clothes(pick(racks::clothes, how));
        else if (what == L"glasses") finish.glasses = Eyewear(pick(racks::glasses, how));
        else if (what == L"back") finish.back = Back(pick(racks::backs, how));
        else if (what == L"set") finish = finish.in(Finish::christmas(ChristmasLook(pick(racks::christmas, how))));
        else if (what == L"ears") finish.ears = Finish::Ears(one({L"own", L"short", L"tall", L"tilted"}));
        else if (what == L"tail") finish.tail = Finish::Tail(one({L"own", L"slim", L"plume", L"brush"}));
        else if (what == L"face") finish.face = Finish::Face(one({L"own", L"round", L"narrow"}));
        else if (what == L"glint") finish.glint = Finish::Glint(one({L"own", L"shine", L"star", L"heart"}));
        else if (what == L"tip") finish.tip = Finish::TailInk(one({L"own", L"tip", L"rings", L"fade"}));
        else if (what == L"tipdye") finish.tipColor = dye;
        else if (what == L"glintdye") finish.glintColor = dye;
        else if (what == L"marks") finish.marks = Finish::Marks(one({L"own", L"socks", L"blaze", L"spots"}));
        else if (what == L"hatdye") finish.hatDye = dye;
        else if (what == L"clothdye") finish.clothDye = dye;
        else if (what == L"glassdye") finish.glassDye = dye;
        else if (what == L"backdye") finish.backDye = dye;
        else if (what == L"markdye") finish.markDye = dye;
        else jobs.push_back(w);
    }
    cat = dressed(cat, finish);
    const int columns = _wtoi(argv[3]), side = _wtoi(argv[4]), rows = int(jobs.size());
    const Size all{columns * side, rows * side};
    const auto page = studio->canvas(all);
    studio->clear(*page, {.93f, .92f, .89f, 1});
    int drawn = 0;
    t = now();
    for (int r = 0; r < rows; r++) {
        wstring job = jobs[size_t(r)];
        double from = 0, to = 1, yaw = -45;
        if (const auto c = job.find(L':'); c != wstring::npos) {
            swscanf(job.c_str() + c + 1, L"%lf-%lf", &from, &to);
            job.resize(c);
        }
        if (const auto c = job.find(L'@'); c != wstring::npos) {
            yaw = _wtof(job.c_str() + c + 1);
            job.resize(c);
        }
        int id = -1;
        for (int i = 0; i < sc_clip_count(); i++)
            if (narrow(job) == sc_clip(i).key)
                id = i;
        const bool gesture = job == L"meme" && finish.meme;
        if (id < 0 && !gesture)
            return 2;
        for (int c = 0; c < columns; c++, drawn++) {
            SCPortrait p{};
            const double t = from + (to - from) * c / std::max(1, columns - 1);
            if (gesture)
                sc_model_flourish(cat->model, finish.meme, t, -1, .06, yaw * pi / 180, side / 1.54 * .8, &p);
            else
                sc_model_portrait(cat->model, id, t, yaw * pi / 180, side / 1.54 * .8, &p);
            studio->draw(*cat, p, *page, (c + .5) * side, (r + .74) * side, cat->finish.coat || !cat->paleLine);
        }
    }
    vector<uint8_t> pixels(size_t(all.wide) * all.high * 4);
    const bool read = studio->read(*page, all, pixels.data(), size_t(all.wide) * 4);
    std::printf("%d pictures, %.2f ms each\n", drawn, 1000 * (now() - t) / std::max(1, drawn));
    if (!measure)
        return read && encode(argv[2], pixels.data(), all.wide, all.high) ? 0 : 1;
    // And one after the other, the way they are needed on the desktop.
    const auto small = studio->canvas({384, 384});
    t = now();
    for (int i = 0; i < 100; i++) {
        SCPortrait p{};
        sc_model_portrait(cat->model, SCRun, i / 100., -.7, 108 * 1.5, &p);
        studio->clear(*small);
        studio->draw(*cat, p, *small, 192, 260);
        vector<uint8_t> one(384 * 384 * 4);
        studio->read(*small, {384, 384}, one.data(), 384 * 4);
    }
    std::printf("drawn and read back in %.2f ms\n", 10 * (now() - t));
    return read && encode(argv[2], pixels.data(), all.wide, all.high) ? 0 : 1;
}
