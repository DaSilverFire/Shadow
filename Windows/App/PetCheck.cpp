// Creator commands run before the singleton, UI, user profile and pointer guard.
#include "PetFiles.hpp"
#include "PetFraming.hpp"
#include "PetJson.hpp"
#include <filesystem>

namespace win::exchange {
namespace {
void report(const string &message, DWORD stream = STD_OUTPUT_HANDLE) {
    HANDLE out = GetStdHandle(stream);
    if ((!out || out == INVALID_HANDLE_VALUE) && AttachConsole(ATTACH_PARENT_PROCESS))
        out = GetStdHandle(stream);
    DWORD written = 0, mode = 0;
    if (GetConsoleMode(out, &mode)) {
        const auto s = wide(message.c_str());
        WriteConsoleW(out, s.data(), DWORD(s.size()), &written, nullptr);
    } else
        WriteFile(out, message.data(), DWORD(message.size()), &written, nullptr);
}

vector<uint8_t> proof(const Cat &pet, int clip = -1) {
    auto studio = Studio::open();
    require(bool(studio), "A Direct3D device is needed for the preview.");
    constexpr int side = 312, pixels = side * 2, width = 4 * side, height = 2 * side;
    auto page = studio->canvas({pixels, pixels});
    require(bool(page), storage);
    vector<uint8_t> sheet(width * height * 4), cell(pixels * pixels * 4);
    struct Shot { int clip; double phase, yaw; };
    const Shot shots[] = {{SCIdle, .03, 0}, {SCIdle, .08, -.67}, {SCIdle, .1, 1.57}, {SCIdle, .31, 2.67},
                          {SCWalk, .21, -1.14}, {SCRun, .52, 1.2}, {SCPurr, .46, -.36}, {SCSleep, .45, -.28}};
    for (int i = 0; i < 8; ++i) {
        constexpr double angles[]{0.,.52,-.23,1.54,.27,-.54,2.8,-1.2};
        const auto shot = clip >= 0 ? Shot{clip, (i+.5)/8., angles[i]} : shots[i];
        Framing frame;
        frame.look(pet, shot.clip, shot.yaw);
        SCPortrait pose{};
        sc_model_portrait(pet.motion(), shot.clip, shot.phase, shot.yaw, pixels * frame.scale, &pose);
        const auto paper = (i + i / 4) % 2 ? Colour{211 / 255.f, 222 / 255.f, 250 / 255.f, 1} :
                                             Colour{1, 237 / 255.f, 200 / 255.f, 1};
        studio->clear(*page, paper);
        require(studio->draw(pet, pose, *page, frame.middle.x * pixels, frame.middle.y * pixels, !pet.paleLine) &&
                studio->read(*page, page->size, cell.data(), pixels * 4), rig);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const int dest = ((i / 4 * side + y) * width + i % 4 * side + x) * 4;
                const auto *src = cell.data() + (2 * y * pixels + 2 * x) * 4;
                for (int c = 0; c < 4; ++c)
                    sheet[dest + c] = uint8_t((src[c] + src[4 + c] + src[pixels * 4 + c] + src[pixels * 4 + 4 + c] + 2) / 4);
            }
    }
    return encode(sheet.data(), width, height);
}

int usage() {
    report("Usage: Shadow.exe --pet-guide | --check-pet FILE | --check-clips FILE [--movement FAMILY] [--out NEW_FOLDER]\n", STD_ERROR_HANDLE);
    return 2;
}
} // namespace

int command(int argc, wchar_t **argv) {
    struct COM {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ~COM() { if (SUCCEEDED(hr)) CoUninitialize(); }
    } apartment;
    try {
        if (argc == 1 && !std::wcscmp(argv[0], L"--pet-guide")) {
            report(guide());
            return 0;
        }
        const bool clipsOnly = argc && !std::wcscmp(argv[0], L"--check-clips");
        if (argc < 2 || (!clipsOnly && std::wcscmp(argv[0], L"--check-pet")) || argc % 2)
            return usage();
        std::optional<SCSpecies> movement;
        wstring folder;
        for (int i = 2; i < argc; i += 2) {
            const wstring flag = argv[i];
            if (flag == L"--movement" && !movement) {
                auto text = narrow(argv[i + 1]);
                for (auto &c : text)
                    if (c >= 'A' && c <= 'Z')
                        c += 'a' - 'A';
                movement = species(text);
            } else if (flag == L"--out" && folder.empty() && *argv[i + 1])
                folder = argv[i + 1];
            else
                return usage();
        }
        PetDraft d;
        if (clipsOnly) {
            PoseBook book;
            book.append(*readClips(argv[1]));
            const auto *base = CatFile::named(speciesInfo(movement.value_or(SCSpeciesCat)).favorite);
            if (!base || !base->available()) base = CatFile::named(L"Shadow");
            require(bool(base), rig);
            d.profile.base = base->name;
            d.profile.nickname = L"Rehearsal";
            d.profile.movement = movement;
            d.profile.animations = checkedActions(std::move(book.takes));
            d.profile = d.profile.clean({});
            d.pet = customized(base->open(), d.profile, {});
        } else d = read(argv[1], movement.value_or(SCSpeciesCat), movement);
        int first = -1;
        Json assigned = Json::array();
        if (d.profile.animations) for (const auto &take : *d.profile.animations)
            if (take.clip >= 0) {
                if (first < 0) first = take.clip;
                assigned.push_back(sc_clip(take.clip).key);
            }
        for (int clip = 0; clip < SCClipCount; ++clip)
            for (double phase : {0., .31, .66, .99}) {
                SCPortrait p{};
                sc_model_portrait(d.pet->motion(), clip, phase, -.34, 108, &p);
                require(p.boneCount == 48, rig);
                for (int bone = 0; bone < 48; ++bone)
                    for (auto value : p.skin[bone])
                        require(std::isfinite(value), rig);
            }
        if (!folder.empty()) {
            const std::filesystem::path out(folder);
            if (std::filesystem::exists(out)) {
                report("Choose a new output folder.\n", STD_ERROR_HANDLE);
                return 2;
            }
            const auto png = proof(*d.pet);
            const auto motion = first >= 0 ? proof(*d.pet, first) : vector<uint8_t>{};
            require(!png.empty() && std::filesystem::create_directory(out), storage);
            const auto recipe = (out / L"Pet.shadowpet").wstring();
            bool created = false, preview = false;
            try {
                write(recipe, d.profile, d.mesh);
                created = true;
                saveBytes((out / L"Preview.png").wstring(), png.data(), png.size(), false);
                preview = true;
                if (first >= 0) saveBytes((out / L"Motion.png").wstring(), motion.data(), motion.size(), false);
            } catch (...) {
                if (preview) DeleteFileW((out / L"Preview.png").c_str());
                if (created)
                    DeleteFileW(recipe.c_str());
                RemoveDirectoryW(folder.c_str());
                throw;
            }
        }
        const auto body = sc_model_mesh(d.pet->model);
        const char *method = !d.profile.fit ? "template" : d.profile.fit->mode == SCBindNamed ? "named" :
                             d.profile.fit->mode == SCBindSolid ? "solid" : "auto";
        const Json record{{"valid", true}, {"name", narrow(d.profile.nickname)}, {"template", narrow(d.profile.base)},
                          {"movement", narrow(speciesInfo(d.pet->movement()).noun)}, {"clips", int(SCClipCount)}, {"bones", 48},
                          {"animations", d.profile.animations ? d.profile.animations->size() : 0}, {"assigned", assigned},
                          {"geometry", method}, {"vertices", d.mesh ? d.mesh->vertices.size() : size_t(body.vertexCount)},
                          {"triangles", d.mesh ? d.mesh->triangles.size() / 3 : size_t(body.indexCount) / 3}};
        report(record.dump() + "\n");
        return 0;
    } catch (const std::exception &e) {
        report(string(e.what()) + "\n", STD_ERROR_HANDLE);
        return 1;
    }
}
} // namespace win::exchange
