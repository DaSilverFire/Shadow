// Compare fixed-pose renders on a private D3D11 texture. No window, input or profile access.
#include "Encode.hpp"
#include "Model.hpp"
#include "RenderComparison.hpp"
#include <cmath>
#include <stdexcept>

using namespace win;
namespace {
constexpr int side = 160, cells = side * side, columns = 8;
using Frame = vector<uint8_t>;
std::string label;
void require(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(label + " " + why);
}

struct Delta {
    int ink = 0, pink = 0, peak = 0, total = 0, outliers = 0, largest = 0;
    Delta(const Frame &a, const Frame &b, bool fixedOutline = true) {
        vector<uint8_t> mark(cells);
        for (int k = 0; k < cells; ++k) {
            const int i = k * 4;
            if (fixedOutline)
                require(a[i + 3] == b[i + 3], "expression changed the silhouette");
            const int r = a[i + 2], g = a[i + 1], blue = a[i];
            const int dr = std::abs(r - b[i + 2]), dg = std::abs(g - b[i + 1]), db = std::abs(blue - b[i]);
            const int d = std::max({dr, dg, db});
            peak = std::max(peak, d);
            total += d;
            outliers += d > 1;
            if (dr + dg + db < 12)
                continue;
            mark[k] = 1;
            ++ink;
            pink += r > 213 && r - g > 65 && blue > g;
        }

        // Eight-connected components, without wrapping the two ends of a row.
        vector<int> todo;
        for (int k = 0; k < cells; ++k) {
            if (!mark[k])
                continue;
            int count = 0;
            mark[k] = 0;
            todo.push_back(k);
            while (!todo.empty()) {
                int i = todo.back();
                todo.pop_back();
                ++count;
                const int x = i % side, y = i / side;
                for (int v = std::max(0, y - 1); v <= std::min(side - 1, y + 1); ++v)
                    for (int u = std::max(0, x - 1); u <= std::min(side - 1, x + 1); ++u) {
                        const int next = v * side + u;
                        if (mark[next]) {
                            mark[next] = 0;
                            todo.push_back(next);
                        }
                    }
            }
            largest = std::max(largest, count);
        }
    }
    // Unchanged hardware draws occasionally differ in a few colour channels.
    bool same() const { return peak <= 20 && total <= 128 && outliers <= 10 && largest <= 3; }
    bool connected() const { return ink > 30 && ink - largest <= 3; }
    void visible() const {
        if (ink <= 30 || ink - largest > 3)
            std::fprintf(stderr, "%s ink %d, largest %d, pink %d\n", label.c_str(), ink, largest, pink);
        require(ink > 30, "hidden mouth");
        require(ink - largest <= 3, "detached mouth");
    }
};

// Hardware can return slightly different colours for unchanged fur in a
// multisampled pixel. A second draw with unlit black fur isolates the mouth.
// The positions, fitted silhouette, pigment used to select ink, depth, jaw
// inserts and production shader stay the same. The real coat is drawn too.
struct Unlit {
    vector<uint8_t> pixels;
    vector<SCPaint> paints;
    Cat pet;
    explicit Unlit(const Cat &source) : pet(source) {
        // Keep source alive for the borrowed byte span. Edited actors now
        // own keyframe tables and cannot be copied as plain mesh structs.
        pet.owner = {sc_model_load(source.model->data, source.model->size), sc_model_close};
        require(bool(pet.owner), "reopen the private lighting control");
        pet.model = pet.owner.get();
        pet.serial = pet.body = Cat::another();
        auto &m = pet.model->mesh;
        pixels.resize(size_t(m.pictureCount) * 4);
        m.pictureSide = 1;
        m.pictures = pixels.data();
        paints.assign(m.paints, m.paints + m.paintCount);
        for (auto &p : paints) {
            if (p.kind == SCPaintByMap) {
                p.kind = SCPaintFlat;
                p.colour[0] = p.colour[1] = p.colour[2] = 0;
            }
        }
        m.paints = paints.data();
    }
};

void controls() {
    label = "comparison controls";
    Frame plain(cells * 4, 0), face(plain);
    const auto square = [&](int x, int y, int size) {
        for (int v = y; v < y + size; ++v)
            for (int u = x; u < x + size; ++u)
                face[(v * side + u) * 4 + 2] = 190;
    };
    square(70, 70, 8);
    require(Delta(face, plain).connected(), "a continuous smile must pass");
    square(99, 99, 2);
    require(!Delta(face, plain).connected(), "four detached pixels must fail");
    require(!Delta(face, plain).same(), "a rear mark must fail");
    require(!Delta(plain, plain).connected(), "an invisible smile must fail");
}

// Step two identical companions. One is popped, then interrupted with the same
// click as the control. There must be no stale expression after the interruption.
void interrupt(const Cat &pet, int hz, int at) {
    using Buddy = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>;
    Buddy pop(sc_create(1234), sc_destroy), control(sc_create(1234), sc_destroy);
    require(bool(pop) && bool(control), "create companions");
    for (auto *buddy : {pop.get(), control.get()}) {
        sc_use_model(buddy, pet.model);
        sc_cursor_mode(buddy, 2);
    }
    SCInput in{};
    in.scale = 1;
    in.screen = {-3000, -1100, 12000, 3000};
    in.pointer = {450, 300};
    auto options = sc_defaults();
    options.idleDelay = 9;
    float last = 0;
    const double dt = 1. / hz;
    for (int i = -hz / 2; i < at + hz / 3; ++i) {
        if (!i)
            sc_pop(pop.get());
        in.now += dt;
        in.pressed = i == at ? SCSecondary : 0;
        const auto frame = sc_step(pop.get(), options, in);
        sc_step(control.get(), options, in);
        SCPortrait a{}, b{};
        sc_portrait(pop.get(), &a);
        sc_portrait(control.get(), &b);
        if (i < at - 1)
            continue;
        const auto delta = std::abs(a.face.articulation - b.face.articulation);
        if (i == at - 1)
            require(delta > .6f, "missing rounded mouth before interruption");
        if (i == at)
            require(frame.clip == SCRight, "click did not take priority");
        // Balloon::advance gives the new action priority on the first tick
        // and fades the old overlay continuously over the following 85 ms.
        if (i >= at) {
            require(delta <= last, "rounding increased while fading out");
            require(a.face.pupil == b.face.pupil && a.face.glint == b.face.glint && a.face.joy == b.face.joy,
                    "overlay replaced the current expression");
            if ((i - at + 1) * dt >= .085)
                require(a.face.jaw == b.face.jaw && delta == 0 && !a.impactAlpha, "stale mouth or ink after interrupted pop");
        }
        last = delta;
    }
}

// Actual poses from the shared engine, including both peaks of the double kiss.
// A coat with and without the same blaze proves that the second shader ran.
void performances(Studio &studio, const wchar_t *path) {
    struct Moment {
        const wchar_t *name;
        int clip, flourish;
        double at;
        bool marked = false;
    };
    constexpr Moment cases[] = {
        {L"Shadow", 0, SCFlourishWave, .445}, {L"Mochi", 0, SCFlourishWave, .445},
        {L"Shadow", SCMeow, 0, .54}, {L"Mochi", SCMeow, 0, .54},
        {L"Biscuit", SCPurr, 0, .43}, {L"Frankie", SCMeow, 0, .54},
        {L"Koda", 0, SCFlourishKiss, .474}, {L"Koda", 0, SCFlourishKiss, .704},
        {L"Sunny", 0, SCFlourishShow, .48}, {L"Latte", SCYawn, 0, .5},
        {L"Shadow", 0, SCFlourishKiss, .617}, {L"Shadow", SCMeow, 0, .54, true},
        {L"Koda", 0, SCFlourishKiss, .704, true}
    };
    constexpr double turns[] = {-2.05, -1.47, -.75, 0, .75, 1.47, 2.05};
    constexpr int across = side * std::size(turns), down = side * std::size(cases);
    Frame sheet(path ? across * down * 4 : 0);
    auto page = studio.canvas({side, side});
    require(bool(page), "pose canvas");
    int row = 0;
    for (const auto &m : cases) {
        label = narrow(m.name) + " pose " + std::to_string(row);
        const auto file = CatFile::named(m.name);
        require(file && file->name == m.name, "missing performer");
        const auto base = file->open();
        require(bool(base), "performer failed to open");
        Finish f;
        if (m.marked)
            f.coat = 0x244a81;
        const auto plain = dressed(base, f);
        if (m.marked)
            f.marks = Finish::Blaze;
        const auto pet = dressed(base, f);
        for (int col = 0; col < int(std::size(turns)); ++col) {
            SCPortrait p{};
            if (m.flourish)
                sc_model_flourish(pet->model, m.flourish, m.at, 1, .14, turns[col], 225, &p);
            else
                sc_model_portrait(pet->model, m.clip, m.at, turns[col], 225, &p);
            p.markCount = 0;
            const auto draw = [&](const Cat &cat) {
                studio.clear(*page, {.88f, .86f, .95f, 1});
                require(studio.draw(cat, p, *page, side * .5 - p.head.x, side * .58 - p.head.y, false), "draw pose");
                Frame pixels(cells * 4);
                require(studio.read(*page, page->size, pixels.data(), side * 4), "read pose");
                return pixels;
            };
            const auto pixels = draw(*pet);
            if (col == 3) {
                if (m.marked)
                    require(Delta(pixels, draw(*plain)).ink > 100, "blaze shader missing");
                p.face.joy = p.face.jaw = p.face.articulation = 0;
                const Delta mouth(pixels, draw(*pet), !pet->dog);
                require(mouth.ink > 3, "missing live expression");
            }
            if (path)
                for (int y = 0; y < side; ++y)
                    std::memcpy(sheet.data() + ((row * side + y) * across + col * side) * 4,
                                pixels.data() + y * side * 4, side * 4);
        }
        ++row;
    }
    if (path)
        require(encode(path, sheet.data(), across, down), "write performance sheet");
    std::printf("PASS %d performances at %d angles, plain and marked coats\n", row, int(std::size(turns)));
}

// Shadow's gold irises must survive both the look-at animation on the Pets
// page and the running head dip on the desktop. Use actual, unmodified poses
// and the normal colours at both display sizes. Nothing moves the real mouse.
void checkTurns(Studio &studio, Studio::Canvas &canvas, const Cat &pet) {
    Frame frame(cells * 4);
    const auto check = [&](SCPortrait p, bool rear, int step) {
        p.markCount = p.poolCount = 0;
        const SCPoint root{side * .5 - p.head.x, side * .51 - p.head.y};
        studio.clear(canvas, {.82f, .81f, .78f, 1});
        require(studio.draw(pet, p, canvas, root.x, root.y, false) &&
                    studio.read(canvas, canvas.size, frame.data(), side * 4), "read turning face");
        const auto a = projectFace(p, root, {.262, -1.232, 1.43, 1}, -2.);
        const auto b = projectFace(p, root, {-.262, -1.232, 1.43, 1}, -2.);
        require(a && b, "project both eye sockets");
        int left = 0, right = 0;
        for (int i = 0; i < cells; ++i) {
            const auto *pixel = frame.data() + 4 * i;
            if (pixel[2] <= 124 || pixel[1] <= 90 || pixel[1] - pixel[0] <= 52)
                continue;
            const double x = i % side + .5, y = i / side + .5;
            if (std::hypot(x - a->x, y - a->y) < std::hypot(x - b->x, y - b->y))
                ++right;
            else
                ++left;
        }
        const bool good = rear ? left + right == 0 : std::min(left, right) >= 3;
        if (!good)
            std::fprintf(stderr, "%s step %d: %d left, %d right iris pixels\n", label.c_str(), step, left, right);
        require(good, rear ? "eye visible through back of head" : "open eye vanished on head turn");
    };
    label = "Shadow head rotation";
    for (int clip : {SCIdle, SCSit, SCRun}) {
        SCPortrait p{};
        sc_model_portrait(pet.model, clip, .2, 0, 290, &p);
        const auto *h = p.skin[5];
        const double offset = std::atan2(-h[1], h[5]);
        for (int deg : {-60, -55, -50, -45, 0, 45, 50, 55, 60, 180}) {
            sc_model_portrait(pet.model, clip, .2, deg * pi / 180 - offset, 290, &p);
            check(p, deg == 180, deg);
        }
    }
    for (bool preview : {true, false}) {
        int seen = 0;
        label = preview ? "Shadow preview" : "Shadow desktop";
        for (int direction : {-1, 1}) {
            std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(80821), sc_destroy);
            sc_use_model(engine.get(), pet.model);
            sc_cursor_mode(engine.get(), 2);
            auto settings = sc_defaults();
            settings.idleDelay = 60;
            SCInput in{};
            in.screen = {0, 0, 3840, 2160};
            in.scale = preview ? 3.15 : 1.;
            for (int k = 0; k < 410; ++k) {
                const double t = k / 60.;
                in.now = 100 + t;
                if (preview) {
                    sc_show(engine.get(), 1, {1850 + direction * 1450 * std::sin(t * 1.4), 510 + 400 * std::cos(t * 2.1)});
                    in.pointer = {1850, 822};
                } else {
                    in.pointer = {1900 + direction * 657 * std::sin(t * 1.95), 1100 + 270 * std::sin(t * 2.39)};
                }
                sc_step(engine.get(), settings, in);
                SCPortrait p{};
                sc_portrait(engine.get(), &p);
                const auto *h = p.skin[5];
                const double yaw = std::remainder(p.yaw + std::atan2(-h[1], h[5]), 2 * pi);
                const auto height = [](const float *m) { return std::hypot(m[2], m[6], m[10]); };
                // Closed lids and genuine profile occlusion are intentional.
                if (std::abs(yaw) > 58 * pi / 180 || std::min(height(p.skin[8]), height(p.skin[13])) <= .8 * height(h))
                    continue;
                check(p, false, k * direction);
                ++seen;
            }
        }
        require(seen >= (preview ? 550 : 300), "missing turn coverage");
        std::printf("PASS %d %s frames with both open eyes\n", seen, label.c_str());
    }
}

// The tongue stays inside the pond and capybara mouths. The gecko
// alone extends it on a deliberate lick. Verify the endpoints in an
// identity head pose, independent of lighting, camera and fur color.
int fittedProfile(const Cat &pet) {
    const int wanted = pet.name == L"Lotus" ? SCMouthAxolotl : pet.name == L"Kiwi" ? SCMouthGecko :
                       pet.name == L"Shelly" ? SCMouthTurtle :
                       (pet.name == L"Oat" || pet.name == L"Clove") ? SCMouthCapybara : SCMouthStandard;
    if (!pet.dog) {
        require(wanted == SCMouthStandard, "custom mouth body has no jaw");
        return wanted;
    }
    const auto mesh = sc_model_mesh(pet.model);
    SCMuzzleMesh result{};
    std::unique_ptr<SCMuzzle, decltype(&sc_muzzle_free)> jaw(
        sc_muzzle_make(pet.model, mesh.vertices, mesh.vertexCount, &result), sc_muzzle_free);
    require(jaw && result.headCount && result.mouthCount && result.fit.profile == wanted,
            "fitted mouth profile");
    if (wanted == SCMouthStandard)
        return wanted;
    const auto anchor = mouthRest(pet);
    const double lip = wanted==SCMouthAxolotl ? 1.282 : wanted==SCMouthGecko ? 1.238 :
                       wanted==SCMouthCapybara ? 1.203 : 1.195;
    require(anchor[0]==0 && std::abs(anchor[1]-result.fit.tipY)<.00001 &&
            anchor[2]==lip && anchor[3]==1, "toy and dream use the fitted lip");
    const auto tip = [&](float articulation) {
        SCPortrait p{};
        p.boneCount = 48;
        for (int n=0;n<p.boneCount;++n)
            p.skin[n][0] = p.skin[n][5] = p.skin[n][10] = 1;
        p.face.jaw = 1;
        p.face.articulation = articulation;
        sc_muzzle_pose(result.fit, &p);
        require(p.boneCount == SCBoneLimit, "jaw motion");
        return p.skin[SCBoneLimit-1][7] - result.fit.tipY;
    };
    require(tip(0) > .04 && tip(1) > .04, "tongue must stay behind the lip");
    require(wanted == SCMouthGecko ? tip(-1)<-.1 : tip(-1)>.04, "only a gecko flicks its tongue");
    return wanted;
}

// Render the fitted heads of pond pets, capybaras and controls using the
// same movement family. Drawing a replacement nose retains the fitted
// mouth, so this also checks the ink path of the cleft-free head material.
void pondChecks(bool software) {
    auto studio = Studio::open(software);
    require(bool(studio), "Direct3D 11");
    auto page = studio->canvas({side,side});
    require(bool(page), "pond target");
    int probes=0, original=0, rendered=0;
    int rawPairs=0, spikes=0, peakRaw=0, peakMedian=0, comparisons=0;
    const int blocks=software ? 1 : 3;
    const wchar_t *names[]{L"Lotus",L"Kiwi",L"Shelly",L"Jun",L"Taffy",L"Brie",L"Biscuit",
                           L"Oat",L"Clove",L"Nimbus",L"Lilac",L"Burr",L"Posy"};
    for (auto *name:names) {
        label = narrow(name);
        const auto *file = CatFile::named(name);
        require(file && file->name == name, "missing mouth fixture");
        const auto base = file->open();
        require(bool(base), "open mouth model");
        const int profile = fittedProfile(*base);
        if (profile) ++probes; else ++original;
        CreatorDesign design;
        auto &art = design.expressions;
        art.style[FaceArt::Nose] = -1;
        art.frames[FaceArt::Nose] = {FaceArt::starter(FaceArt::Nose, false)};
        require(design.valid(), "valid custom nose");
        Finish f;
        f.creator = CreatorRef(design);
        const auto edited = dressed(base, f);
        const auto center = mouthRest(*base);
        for (double turn:{-.72,0.,.72}) {
            SCPortrait pose{};
            sc_model_portrait(base->model,SCMeow,.54,turn,452,&pose);
            const auto focus = projectFace(pose, {}, center, -2.).value_or(pose.head);
            pose.markCount=pose.poolCount=0;
            auto sample = [&](const Cat &cat, float opening, float voice) {
                pose.face = {};
                pose.face.jaw=opening;
                pose.face.articulation=voice;
                studio->clear(*page);
                require(studio->draw(cat,pose,*page,side/2-focus.x,side/2-focus.y,false), "draw pond mouth");
                Frame image(cells*4);
                require(studio->read(*page,page->size,image.data(),side*4),"read pond mouth");
                ++rendered;
                return image;
            };
            // Isolate occasional driver-dependent color rounding by taking
            // independent measurements before and after the edit. Keep the
            // existing final thresholds. Software and alpha are always exact.
            const auto material=base->finish;
            const auto model=base->model;
            pose.face={};
            const auto initial=pose;
            const auto measure = [&] {
                std::array<Frame,3> medians;
                for (int k=0;k<blocks;++k) {
                    CoatDraws set;
                    for (auto &frame:set) {
                        frame=sample(*base,0,0);
                        require(std::memcmp(&pose,&initial,sizeof pose)==0 &&
                                base->finish==material && base->model==model,"unchanged pose, head and finish");
                    }
                    medians[k]=steadyCoat(set,side,10*cells/(128*128));
                    require(!medians[k].empty(),"identical mouth coverage and bounded noise");
                    for (size_t i=0;i<set.size();++i) {
                        const Delta raw(set[i],set[0]);
                        peakRaw=std::max(peakRaw,raw.peak);
                        if (i) { ++rawPairs; if (!raw.same()) ++spikes; }
                        const ThumbnailDifference diff(set[i],medians[k],side);
                        require(!diff.alpha && diff.peak<=64 && diff.total<=128*cells/(128*128) &&
                                diff.aboveOne<=10*cells/(128*128) && diff.distinct<=2*cells/(128*128) &&
                                (!software || !diff.total), "stable repeated mouth draws");
                    }
                }
                if (!software) {
                    for (size_t i=0;i<medians[0].size();++i) {
                        auto &m=medians[0][i];
                        const auto a=medians[1][i], b=medians[2][i];
                        m=std::clamp(m,std::min(a,b),std::max(a,b));
                    }
                }
                return std::move(medians[0]);
            };
            const auto compare = [&](const Frame &left,const Frame &right,const char *why) {
                const Delta d(left,right);
                ++comparisons;
                peakMedian=std::max(peakMedian,d.peak);
                if (!d.same() || file->name==L"Jun")
                    std::printf("DIFF %s %.2f %s peak %d total %d over %d largest %d\n",label.c_str(),
                                turn,why,d.peak,d.total,d.outliers,d.largest);
                require(d.same() && (!software || !d.total), why);
            };
            const auto neutral=measure();
            compare(neutral,measure(),"stock face before editing");
            const auto open=sample(*base,.94f,0);
            const auto call=sample(*base,.94f,1);
            const auto lick=sample(*base,.94f,-1);
            const auto nose=sample(*edited,0,0);
            const auto restored=measure();
            require(Delta(neutral,open,false).ink>20 && Delta(neutral,call,false).ink>20,
                    "jaw opens in both states");
            if (profile==SCMouthGecko && turn==0)
                require(Delta(lick,open,false).ink>12, "gecko tongue flick is visible");
            if (turn==0)
                require(Delta(nose,neutral,false).ink>6, "custom nose ink is visible");
            compare(neutral,restored,"stock face restored");
        }
    }
    require(probes==5 && original==8 && rendered==39*(4+3*7*blocks) && comparisons==78,
            "complete mouth comparison");
    std::printf("PASS %d raw pairs (%d outside single-pair bound, peak %d), %d median comparisons peak %d, "
                "exact alpha and CPU, WARP %d\n",rawPairs,spikes,peakRaw,comparisons,peakMedian,int(software));
    std::printf("PASS 3 pond pets, 2 capybaras, 8 standard controls, %d frames, custom ink and restored faces\n",rendered);
}

void run(const wchar_t *path, const wchar_t *poses, bool warp) {
    controls();
    label = warp ? "software" : "default";
    auto studio = Studio::open(warp);
    require(bool(studio), "Direct3D 11");
    auto page = studio->canvas({side, side});
    require(bool(page), "mouth canvas");
    // Each base model and Creator coat needs a row. Count rigs from the
    // catalog separately from the renders so missing views still fail.
    const auto &files = CatFile::all();
    const auto &looks = PetDesign::all();
    require(files.size() == 118 && looks.size() == 32, "incomplete model or coat catalog");
    const int rows = int(files.size() + looks.size());
    int canineRows = 0;
    for (const auto &file : files)
        if (canine(file.family))
            canineRows += 1 + int(std::count_if(looks.begin(), looks.end(), [&](const auto &look) { return look.base == file.name; }));
    const int paintedRows = rows - canineRows;
    Frame sheet(path ? size_t(columns) * rows * cells * 4 : 0);
    int row = 0, views = 0, rear = 0, variations = 0, pants = 0, profiles = 0, winks = 0, interrupted = 0;
    int tuckedViews=0, tuckedProfiles=0;
    const auto inspect = [&](const Cat &pet, const wstring &name) {
        label = narrow(name);
        require(row < rows, "unexpected design");
        const int profile = fittedProfile(pet);
        const auto rest = mouthRest(pet);
        require(rest[3] > 0, "missing lip");
        const Unlit unlit(pet);
        if (!pet.dog) {
            // Follow the actual lens through the transition into the eyelid.
            // Three narrow columns of contrast catch an empty band at half closure.
            for (int sign : {-1, 1})
                for (int step = 0; step <= 12; ++step) {
                    const double phase = .325 + .006 * step;
                    SCPortrait pose{};
                    sc_model_flourish(pet.model, SCFlourishWave, phase, sign, .06, 0, 640, &pose);
                    const double eye = pet.family == SCSpeciesRabbit ? .323 : .262;
                    const auto center = projectFace(pose, {}, {sign * eye, -1.23, 1.439, 1}, -2);
                    require(bool(center), "project wink");
                    pose.markCount = 0;
                    const int mid = side / 2;
                    studio->clear(*page);
                    require(studio->draw(pet, pose, *page, mid - center->x, mid - center->y, false), "draw wink");
                    Frame frame(cells * 4);
                    require(studio->read(*page, page->size, frame.data(), side * 4), "read wink");
                    const int dx = int(.052 * pose.span), dy = std::min(mid - 1, int(.176 * pose.span));
                    int contrast = 0;
                    for (int x : {-dx, 0, dx}) {
                        int lo = 255, hi = 0;
                        for (int y = -dy; y <= dy; ++y) {
                            const auto *px = &frame[((mid + y) * side + mid + x) * 4];
                            const int light = (3 * px[2] + 6 * px[1] + px[0]) / 10;
                            lo = std::min(lo, light);
                            hi = std::max(hi, light);
                        }
                        contrast += hi - lo;
                    }
                    if (contrast <= 90)
                        std::fprintf(stderr, "%s eye %d at %.3f contrast %d\n", label.c_str(), sign, phase, contrast);
                    require(contrast > 90, "lost contrast during wink");
                    ++winks;
                }
        }
        const auto save = [&](const Frame &f, int col) {
            if (!path)
                return;
            for (int y = 0; y < side; ++y) {
                auto *to = sheet.data() + ((row * side + y) * columns + col) * side * 4;
                std::memcpy(to, f.data() + y * side * 4, side * 4);
            }
        };
        constexpr double turns[] = {-1., -.55, 0., .55, 1., 3.141592653589793, -1.5, 1.5};
        for (int i = 0; i < (pet.dog ? 8 : 6); ++i) {
            const auto view = narrow(name) + " view " + std::to_string(i);
            label = view;
            SCPortrait p{};
            sc_model_portrait(pet.model, SCMeow, .54, turns[i], 640, &p);
            require(p.boneCount > 6 && p.span > 0, "invalid pose");
            p.markCount = 0;
            const auto center = projectFace(p, {}, rest, pet.dog ? -2. : .32).value_or(p.head);
            const auto render = [&](const Cat &subject, bool mouth = true) {
                studio->clear(*page);
                require(studio->draw(subject, p, *page, side / 2 - center.x, side / 2 - center.y, false, true, nullptr, mouth), "draw");
                Frame frame(cells * 4);
                require(studio->read(*page, page->size, frame.data(), side * 4), "read");
                return frame;
            };
            p.face = {};
            const auto draw = [&] { return render(pet); };
            const auto ink = [&] { return render(unlit.pet); };
            // A rabbit has a painted nose even at rest. Isolate its mouth
            // against the very same face with that layer disabled.
            const bool rabbit = pet.family == SCSpeciesRabbit;
            const auto plain = render(pet, !rabbit), neutral = render(unlit.pet, !rabbit);
            if (i == 2) {
                const auto still = ink();
                const float jaw = p.skin[6][3];
                p.skin[6][3] += 2;
                require(Delta(ink(), still).same(), "second jaw insert");
                p.skin[6][3] = jaw;
                if (rabbit) {
                    p.face.jaw = .036f;
                    require(Delta(ink(), still).ink > 8, "rabbit nose did not twitch");
                    p.face.jaw = 0;
                }
            }
            p.face.joy = 1;
            if (pet.dog) {
                // Unlike the painted cat smile, the dog's chin and tongue extend
                // beyond the original silhouette. A bark draws the tongue inside.
                p.face.jaw = .82f;
                const auto pant = draw(), pantMask = ink();
                p.face.articulation = 1;
                const auto bark = draw(), barkMask = ink();
                const auto tongue = [&](const Frame &frame) {
                    int pixels = 0, outside = 0;
                    for (int j = 0; j < cells * 4; j += 4) {
                        const int r = frame[j + 2], g = frame[j + 1], b = frame[j];
                        if (r > 164 && r - g > 51 && b > g + 2 && b > 57 &&
                            std::memcmp(&frame[j], &plain[j], 4) != 0) {
                            ++pixels;
                            outside += plain[j + 3] < 12;
                        }
                    }
                    return std::pair{pixels, outside};
                };
                const auto [pink, outside] = tongue(pant);
                const int tucked = tongue(bark).first;
                if (i == 5) {
                    require(!pink && !tucked, "tongue visible through the back of the head");
                    for (const auto *part : {&pantMask, &barkMask})
                        require(Delta(*part, neutral).same(), "rear leak through the fitted jaw");
                    for (const auto *part : {&pant, &bark}) {
                        const auto delta = Delta(*part, plain);
                        if (warp)
                            require(delta.total < 255, "rear coat changed on a bark");
                    }
                    rear += 2;
                    continue;
                }
                if (profile != SCMouthStandard) {
                    require(Delta(plain,pant,false).ink>20 && Delta(plain,bark,false).ink>20,
                            "jaw must open on a call and an idle breath");
                    ++tuckedViews;
                    if (i>=6) ++tuckedProfiles;
                    save(pant, i<5 ? i : i-1);
                    if (i==2) save(bark,7);
                    continue;
                }
                if (pink <= 28 || pink <= tucked || (i >= 6 && outside <= 8))
                    std::fprintf(stderr, "%s pant %d, bark %d, outside %d\n", label.c_str(), pink, tucked, outside);
                require(pink > 28 && pink > tucked, "tongue must retract on a bark");
                ++pants;
                if (i >= 6) {
                    require(outside > 8, "side tongue must come past the lip");
                    ++profiles;
                }
                save(pant, i < 5 ? i : i - 1);
                if (i == 2)
                    save(bark, 7);
                continue;
            }
            Frame closed;
            for (int jaw = 0; jaw <= 1; ++jaw) {
                label = view + (jaw ? " open" : " closed");
                p.face.jaw = float(jaw);
                const auto frame = draw();
                const Delta change(frame, plain), mask(ink(), neutral);
                if (i == 5) {
                    require(mask.same() && (!warp || change.same()), "visible from the back");
                    ++rear;
                    continue;
                }
                mask.visible();
                require(change.largest > 30, "no expression on actual coat");
                if (warp)
                    change.visible();
                ++views;
                if (jaw)
                    save(frame, i);
                if (i != 2)
                    continue;
                if (!jaw) {
                    closed = frame;
                    save(frame, 5);
                    continue;
                }
                require(change.pink > 8, "hidden tongue");
                require(Delta(frame, closed).ink > 30, "jaw did not open");
                for (int sign : {-1, 1}) {
                    label = view + (sign < 0 ? " lick" : " call");
                    p.face.articulation = float(sign);
                    const auto pose = draw();
                    Delta(ink(), neutral).visible();
                    require(Delta(pose, plain).largest > 30, "hidden expression on actual coat");
                    if (warp)
                        Delta(pose, plain).visible();
                    require(Delta(pose, frame).ink > 8, "articulation had no effect");
                    save(pose, sign < 0 ? 6 : 7);
                    ++variations;
                }
            }
        }
        std::printf("Checked %s\n", narrow(name).c_str());
        ++row;
    };
    for (const auto &file : files) {
        const auto base = file.open();
        require(bool(base), "opening pet");
        label = narrow(file.name);
        if (file.name == L"Shadow")
            checkTurns(*studio, *page, *base);
        for (int hz : {30, 60, 120}) {
            for (double t : {.34, .47, .617, .76, .905}) {
                interrupt(*base, hz, int(std::lround(hz * t)));
                ++interrupted;
            }
        }
        inspect(*base, file.name);
        for (const auto &d : looks) {
            if (d.base != file.name)
                continue;
            Finish f;
            f.selectLook(&d);
            const auto pet = dressed(base, f);
            require(bool(pet), "fitting design");
            inspect(*pet, d.key);
        }
    }
    require(interrupted == int(files.size()) * 15, "missing interruption trials");
    std::printf("PASS %d interrupted pops against matched controls\n", interrupted);
    performances(*studio, poses);
    require(row == rows && views == paintedRows * 10 && rear == rows * 2 && variations == paintedRows * 2 &&
                tuckedViews == 35 && tuckedProfiles == 10 && pants == (canineRows-5)*7 &&
                profiles == (canineRows-5)*2 && winks == paintedRows*26, "missing coverage");
    std::printf("PASS %d eye samples over both winks on cats and rabbits\n", winks);
    if (path)
        require(encode(path, sheet.data(), columns * side, rows * side), "write sheet");
    std::printf("PASS %d designs, %d connected cat and rabbit mouths, %d rear views, %d licks and calls\n", row, views, rear, variations);
    std::printf("PASS %d canine-rig pants and barks, %d tongues beyond the lip in profile\n", pants, profiles);
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM initialization");
        if (argc==2 && (!std::wcscmp(argv[1], L"--pond") || !std::wcscmp(argv[1], L"--pond-warp"))) {
            pondChecks(!std::wcscmp(argv[1], L"--pond-warp"));
            CoUninitialize();
            return 0;
        }
        const bool warp = argc == 2 && !std::wcscmp(argv[1], L"--warp");
        run(!warp && argc > 1 ? argv[1] : nullptr, argc > 2 ? argv[2] : nullptr, warp);
        CoUninitialize();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
