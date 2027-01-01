#include "PhotoLens.hpp"
#include "Letters.hpp"
#include "NewYearArt.hpp"

namespace win::photo {
const vector<Pose> &poses() {
    static const auto list = [] {
        vector<Pose> all;
        auto clips = [&](int group, std::initializer_list<int> items) {
            for (int item : items)
                all.push_back({group, item});
        };
        clips(0, {SCSit, SCIdle, SCBoth, SCStretch, SCSleep, SCMeow, SCWonder, SCRun});
        for (int i = 1; i <= sc_trick_count(); ++i)
            all.push_back({1, -1, i});
        clips(2, {SCWalk, SCListen, SCTailChase});
        clips(3, {SCLeft, SCRight, SCRoll, SCSpin, SCTrip, SCTeeter, SCCoin, SCCopter, SCTimber, SCPurr,
                  SCStalk, SCPounce, SCType, SCGroove, SCPerk, SCLoading});
        clips(4, {SCPuff, SCTiny, SCRear, SCDuck, SCHuddle, SCStar, SCBoop});
        clips(5, {SCYawn, SCScratch, SCGroom, SCKnead, SCLie, SCDream, SCBelly, SCResettle, SCWake});
        clips(6, {SCEat, SCYum, SCLeap, SCPeek});
        return all;
    }();
    return list;
}

double Pose::peak() const {
    if (trick)
        return sc_trick_peak(trick);
    double t = .15;
    switch (clip) {
    case SCLeft:
    case SCRight:
    case SCBoth:
        t = .23;
        break;
    case SCMeow:
        t = .38;
        break;
    case SCSpin:
    case SCTrip:
    case SCCoin:
    case SCCopter:
    case SCTimber:
        t = .70;
        break;
    case SCTeeter:
        t = .69;
        break;
    case SCPuff:
    case SCTiny:
    case SCRear:
    case SCHuddle:
    case SCStar:
        t = .36;
        break;
    case SCDuck:
        t = .32;
        break;
    case SCBoop:
    case SCGroom:
        t = .30;
        break;
    case SCStretch:
    case SCWake:
        t = .55;
        break;
    case SCRoll:
        t = .80;
        break;
    case SCRun:
        t = .42;
        break;
    case SCPurr:
        t = .22;
        break;
    }
    const auto info = sc_clip(clip);
    return double(sc_frame(clip, t)) / std::max(1, info.frames - (info.loops ? 0 : 1));
}

wstring Pose::title(const Cat &cat) const {
    if (trick)
        return wide(sc_trick_name(trick));
    auto label = wide(sc_model_clip(cat.motion(), clip).title);
    for (size_t i = label.find(L" his "); i != wstring::npos; i = label.find(L" his ", i))
        label.erase(i, 4);
    return label;
}

void Shot::choose(int index) {
    const int n = int(poses().size());
    pose = (index % n + n) % n;
    phase = choice().peak();
}

wstring Shot::inscription() const {
    if (sticker())
        return {};
    wstring text;
    letters::replace(text, 0, 0, caption, 32, 1024);
    constexpr auto spaces = L" \t\r\n\u00a0\u1680\u2000\u2001\u2002\u2003\u2004\u2005\u2006"
                            L"\u2007\u2008\u2009\u200a\u2028\u2029\u202f\u205f\u3000";
    const auto begin = text.find_first_not_of(spaces);
    return begin == wstring::npos ? L"" : text.substr(begin, text.find_last_not_of(spaces) - begin + 1);
}

wstring Shot::filename(const wstring &name) const {
    auto base = letters::clean(name, 220);
    for (auto &c : base)
        if (c < 32 || std::wcschr(L"<>:\"/\\|?*", c))
            c = L'-';
    base.erase(0, base.find_first_not_of(L". "));
    base.erase(base.find_last_not_of(L". ") + 1);
    // A dot after a DOS device name would still reserve that name, even
    // with the scene and .png appended. Keep a single final extension.
    std::replace(base.begin(), base.end(), L'.', L'-');
    return (base.empty() ? L"Pet" : base) + L" – " + scenes[scene] + L".png";
}

namespace {
// Measure a small silhouette, then draw the original rig at the requested
// resolution. Retain the wrist sparks and hearts of tricks. Only the print
// has floor contacts, and neither output contains desktop speech or prompts.
Cutout expose(Studio &studio, const Cat &cat, const Shot &shot, int pixels) {
    constexpr int side = 224;
    constexpr Spot anchor{side * .5, side * .68};
    const double yaw = shot.degrees * pi / 180;
    double size = side * .48;
    auto proof = studio.canvas({side, side});
    if (!proof || !cat.motion())
        return {};
    const auto &which = shot.choice();
    vector<uint8_t> data(side * side * 4);
    for (int pass = 0; pass < 5; ++pass) {
        SCPortrait p{};
        if (which.trick)
            sc_model_trick(cat.motion(), which.trick, shot.phase, -1, .085, yaw, size, &p);
        else {
            sc_model_portrait(cat.motion(), which.clip, shot.phase, yaw, size, &p);
            p.markCount = 0;
        }
        if (!std::isfinite(p.span) || p.span <= 0)
            return {};
        const int count = std::exchange(p.poolCount, 0);
        p.impactAlpha = 0;
        studio.clear(*proof);
        if (!studio.draw(cat, p, *proof, anchor.x, anchor.y, false) ||
            !studio.read(*proof, proof->size, data.data(), side * 4))
            return {};
        int left = side, top = side, right = 0, bottom = 0;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                if (data[4 * (y * side + x) + 3]) {
                    left = std::min(left, x);
                    top = std::min(top, y);
                    right = std::max(right, x + 1);
                    bottom = std::max(bottom, y + 1);
                }
        if (left >= right || top >= bottom)
            return {};
        if (left < 2 || top < 2 || right > side - 2 || bottom > side - 2) {
            size *= .7;
            continue;
        }
        const int width = right - left + 4, height = bottom - top + 4;
        const double k = double(pixels) / std::max(width, height);
        const Spot root{(anchor.x - left + 2) * k, (anchor.y - top + 2) * k};
        // Project in the measured frame, before rounding the final canvas to
        // whole pixels. A high jump fades the pools and raises the feet.
        Cutout result;
        const double c = std::cos(p.yaw), s = std::sin(p.yaw);
        for (int i = 0; i < count; ++i) {
            const auto &pool = p.pools[i];
            const double x = pool[0], y = pool[1], z = pool[2], r = pool[3];
            const double gap = std::max(0., z - .83 * r);
            const double weight = pool[4] * std::exp(-1.82 * gap);
            if (weight <= .006)
                continue;
            const double px = anchor.x + p.span * (x * c - y * s + .046 * z);
            const double py = anchor.y - p.span * (x * s + y * c - .055 * z) * std::sin(p.elevation);
            result.contacts.push_back({(px - left + 2) / width, (py - top + 2) / height,
                                       p.span * (1.6 * r + .32 * gap) / width,
                                       p.span * (.79 * r + .22 * gap) / height,
                                       std::min(.38, weight * .86)});
        }
        for (int i = 0; i < p.markCount; ++i) {
            auto &m = p.marks[i];
            m.at.x *= k;
            m.at.y *= k;
            m.size *= k;
        }
        p.span *= k;
        auto frame = studio.canvas(
            {std::min(pixels, int(std::ceil(width * k))), std::min(pixels, int(std::ceil(height * k)))});
        if (!frame || !frame->page)
            return {};
        studio.clear(*frame);
        if (!studio.draw(cat, p, *frame, root.x, root.y, false))
            return {};
        result.actor = frame;
        result.head = root + Spot{p.head.x * k, p.head.y * k};
        result.span = p.span;
        return result;
    }
    return {};
}

// Create a paper-colored mask once per camera angle. Tinting the premultiplied
// pixels directly also works on devices without the Direct2D effects pipeline.
bool makeBorder(Studio &studio, Cutout &pet) {
    if (pet.border)
        return true;
    const auto size = pet.actor->size;
    vector<uint8_t> bgra(size_t(size.wide) * size.high * 4);
    if (!studio.read(*pet.actor, size, bgra.data(), size.wide * 4))
        return false;
    for (size_t i = 0; i < bgra.size(); i += 4) {
        const int a = bgra[i + 3];
        bgra[i] = uint8_t((249 * a + 127) / 255);
        bgra[i + 1] = uint8_t((253 * a + 127) / 255);
        bgra[i + 2] = uint8_t(a);
    }
    const auto format = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    return SUCCEEDED(studio.pen()->CreateBitmap({UINT(size.wide), UINT(size.high)}, bgra.data(),
                                                UINT(size.wide * 4), &format, pet.border.put()));
}

void place(Ui &u, const Cutout &pet, const Shot &shot, Box scene) {
    const double w = pet.actor->size.wide, h = pet.actor->size.high;
    const bool sticker = shot.sticker();
    const double size = std::clamp(shot.size, .55, 1.);
    const bool festive = shot.scene == NewYear;
    const double scale = std::min(scene.h * (sticker ? .94 : festive ? .625 : .825) / h,
                                  scene.w * (sticker ? .94 : .76) / w) * size;
    const double feet = scene.bottom() - scene.h * (festive ? .09 : .133);
    Box box = Box::around(scene.middle(), w * scale, h * scale);
    if (sticker) {
        for (int i = 0; i < 24; ++i) {
            const double turn = i * pi / 12;
            u.picture(pet.border.get(), box.moved(7 * std::cos(turn), 7 * std::sin(turn)));
        }
    } else if (shot.portrait) {
        // A close-up can run into the lower edge of the print. Follow the
        // posed head while reserving the full height of the ears or headwear.
        const double headX = std::clamp(pet.head.x, w * .12, w * .88);
        const double headY = std::clamp(pet.head.y, h * .19, h * .75);
        const double room = festive ? .71 * scene.h : scene.h;
        const double k = room * size / std::max({headY / .62, pet.span * 1.78, h * .50});
        const double y =
            std::max(scene.y + scene.h * (festive ? .29 : .035), scene.bottom() - (headY + .69 * pet.span) * k);
        box = {scene.middle().x - headX * k, y, w * k, h * k};
    } else
        box.y = feet - box.h;
    if (!sticker) {
        u.clip(scene);
        shadows(u, box, pet.contacts);
    }
    u.picture(pet.actor->page.get(), box);
    if (!sticker)
        u.unclip();
}
} // namespace

Image badge(Studio &studio, const Cat &pet, int trick) {
    if (trick < 1 || trick > sc_trick_count())
        return {};
    const auto &all = poses();
    const auto it =
        std::find_if(all.begin(), all.end(), [trick](const Pose &p) { return p.trick == trick; });
    if (it == all.end())
        return {};
    Shot sample;
    sample.choose(int(it - all.begin()));
    sample.degrees = -13;
    return expose(studio, pet, sample, 112).actor;
}

ID2D1Bitmap1 *Lens::tile(Ui &u, Scene scene, int year) {
    if (scene == Sticker)
        return nullptr;
    auto &image = tiles[scene];
    if (scene == NewYear && year != tileYear) {
        image.reset();
        tileYear = year;
    }
    if (!image) {
        u.lift();
        // A small independent copy for the chooser. Generating the other
        // three choices must not evict the full-size image under the pet.
        // Retain the full panorama. A wide chooser must not crop a second
        // time from a thumbnail already cut to the shape of a print.
        const Size tileSize = scene == NewYear ? Size{306, 200} : Size{640, 200};
        image = u.studio.canvas(tileSize);
        if (image && image->page) {
            Ui tile(u.studio);
            tile.begin(*image, 1, 0, {});
            RoomArt art;
            const Box bounds{0, 0, double(tileSize.wide), double(tileSize.high)};
            const bool ok = scene == NewYear ? paintNewYear(tile, bounds, year, 0)
                                             : backdrop(art, tile, scene, bounds);
            if (!tile.end() || !ok)
                image.reset();
        }
        u.lower();
    }
    return image ? image->page.get() : nullptr;
}

Image Lens::picture(Studio &studio, const Cat &cat, const Shot &shot, bool large) {
    const Sample key{cat.serial, shot.pose, shot.phase, shot.degrees};
    Cutout full;
    auto &pet = large ? full : cutout;
    if (large || !pet.actor || key != sample) {
        pet = expose(studio, cat, shot, large ? 1408 : 576);
        if (!large)
            sample = key;
    }
    if (!pet.actor)
        return {};
    if (shot.sticker() && !makeBorder(studio, pet))
        return {};
    const Size pixels = large ? shot.output() : Size{shot.sticker() ? 576 : 768, 576};
    auto print = studio.canvas(pixels);
    if (!print || !print->page)
        return {};
    const auto text = shot.inscription();
    const Box scene =
        shot.sticker() ? Box{0, 0, 480, 480} : Box{14, 14, 612, text.empty() ? 452. : 394.};
    studio.clear(*print, shot.sticker() ? Colour{0, 0, 0, 0} : Colour{1, 249.f / 255, 235.f / 255, 1});
    Ui u(studio);
    u.begin(*print, pixels.high / 480., 0, {});
    if (!shot.sticker()) {
        // Crop directly into the print. Removing a caption reveals more
        // height without stretching the horizon or changing the lens.
        const bool ready = shot.scene == NewYear
                               ? paintNewYear(u, scene, shot.year ? shot.year : celebrationYear(), shot.fireworks)
                               : backdrop(studio.rooms, u, shot.scene, scene);
        if (!ready) {
            u.end();
            return {};
        }
        if (!text.empty())
            caption(u, text);
    }
    place(u, pet, shot, scene);
    if (!u.end() || studio.lost())
        return {};
    return print;
}

vector<uint8_t> Lens::png(Studio &s, const Cat &cat, const Shot &shot) {
    const auto image = picture(s, cat, shot, true);
    if (!image)
        return {};
    const auto size = image->size;
    vector<uint8_t> data(size_t(size.wide) * size.high * 4);
    if (!s.read(*image, size, data.data(), size.wide * 4))
        return {};
    return encode(data.data(), size.wide, size.high);
}
} // namespace win::photo
