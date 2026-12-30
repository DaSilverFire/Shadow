#include "Model.hpp"
#include "Purr.hpp"
#include "Packed.hpp"
#include "Voice.hpp"
#include "MotionKeys.hpp"
#include "WildMotion.hpp"
#include "PetFit.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
using namespace shadow;

namespace {
struct Header {
    char magic[8];
    uint32_t version, checksum;
    char name[32];
    uint32_t bones, clips, channels, frames, vertices, indices, parts, paints, pictures, side;
    uint32_t names, rest, length, clipTable, tracks, vertexData, indexData, partTable, paintTable, pixels;
};
static_assert(sizeof(Header) == 128);
struct ClipRow {
    char key[12], title[24], family[16];
    float seconds;
    uint32_t frames, first, loops;
    float stride;
    uint32_t spare[2];
};
static_assert(sizeof(ClipRow) == 80);
static_assert(sizeof(SCVertex) == 40 && sizeof(SCPart) == 16 && sizeof(SCPaint) == 32);

uint32_t crc32(const uint8_t *data, size_t size) {
    // Eight bytes at a time, as this is most of the work of opening him.
    static const auto table = [] {
        std::array<std::array<uint32_t, 256>, 8> t{};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[0][i] = c;
        }
        for (size_t k = 1; k < 8; k++)
            for (size_t i = 0; i < 256; i++)
                t[k][i] = t[0][t[k - 1][i] & 255] ^ (t[k - 1][i] >> 8);
        return t;
    }();
    uint32_t c = ~0u;
    for (; size >= 8; size -= 8, data += 8) {
        uint32_t a, b;
        std::memcpy(&a, data, 4), std::memcpy(&b, data + 4, 4);
        a ^= c;
        c = table[7][a & 255] ^ table[6][a >> 8 & 255] ^ table[5][a >> 16 & 255] ^ table[4][a >> 24] ^
            table[3][b & 255] ^ table[2][b >> 8 & 255] ^ table[1][b >> 16 & 255] ^ table[0][b >> 24];
    }
    while (size--)
        c = table[0][(c ^ *data++) & 255] ^ (c >> 8);
    return ~c;
}
FILE *openFile(const char *path) {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
    if (!n)
        return nullptr;
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide.data(), n);
    return _wfopen(wide.c_str(), L"rb");
#else
    return std::fopen(path, "rb");
#endif
}
constexpr size_t largest = 256 * 1024 * 1024;
/// A packed one, the way his file was.
bool unpacked(const uint8_t *file, size_t size, std::vector<uint8_t> &to) {
    Packed p;
    std::memcpy(&p, file, sizeof p);
    if (p.size < sizeof(Header) || p.size > largest)
        return false;
    to.resize(p.size);
    return unpack(p, file + sizeof p, size - sizeof p, to.data());
}
/// The head of a packed one is shorter than that of his file.
int packedDog(const Header &h) {
    Packed p;
    std::memcpy(&p, &h, sizeof p);
    return p.isDog();
}
int colour(const float from[3], float rgb[3]) {
    for (int k = 0; k < 3; k++)
        if (!(from[k] >= 0 && from[k] <= 1))
            return 0;
    std::copy_n(from, 3, rgb);
    return 1;
}
} // namespace

std::unique_ptr<SCModel> SCModel::open(const char *path) {
    if (!path || !*path)
        return nullptr;
    const std::unique_ptr<FILE, int (*)(FILE *)> f(openFile(path), std::fclose);
    if (!f || std::fseek(f.get(), 0, SEEK_END))
        return nullptr;
    const long size = std::ftell(f.get());
    if (size < long(sizeof(Header)) || size > long(largest) || std::fseek(f.get(), 0, SEEK_SET))
        return nullptr;
    auto m = std::make_unique<SCModel>();
    {
        // One that is packed isn't needed for long, and leaves nothing behind.
        const Scratch bytes{size_t(size)};
        if (!bytes.data || std::fread(bytes.data, 1, bytes.size, f.get()) != bytes.size)
            return nullptr;
        if (!Packed::isOne(bytes.data, bytes.size))
            m->file.assign(bytes.data, bytes.data + bytes.size);
        else if (!unpacked(bytes.data, bytes.size, m->file))
            return nullptr;
    }
    m->data = m->file.data();
    m->size = m->file.size();
    if (!m->parse())
        return nullptr;
    m->study();
    return m;
}
std::unique_ptr<SCModel> SCModel::load(const void *file, uint64_t size) {
    if (!file || size < sizeof(Header) || size > largest || reinterpret_cast<uintptr_t>(file) % 4)
        return nullptr;
    auto m = std::make_unique<SCModel>();
    m->data = static_cast<const uint8_t *>(file);
    m->size = size_t(size);
    if (Packed::isOne(file, m->size)) {
        if (!unpacked(m->data, m->size, m->file))
            return nullptr;
        m->data = m->file.data();
        m->size = m->file.size();
    }
    if (!m->parse())
        return nullptr;
    m->study();
    return m;
}

bool SCModel::parse() {
    Header h;
    std::memcpy(&h, data, sizeof h);
    if (std::memcmp(h.magic, "SHDWCAT1", 8) || h.version != 1 || h.channels != Pose::channels ||
        h.clips != SCClipCount || h.bones < 1 || h.bones > boneLimit || h.side < 1 || h.side > 4096)
        return false;
    const uint8_t *body = data + sizeof h;
    const uint64_t room = size - sizeof h;
    if (crc32(body, size_t(room)) != h.checksum)
        return false;
    const auto fits = [&](uint32_t offset, uint64_t count, uint64_t each) {
        return offset % 4 == 0 && offset <= room && count * each <= room - offset;
    };
    if (!fits(h.names, h.bones, 24) || !fits(h.rest, h.bones, 64) || !fits(h.length, h.bones, 4) ||
        !fits(h.clipTable, h.clips, sizeof(ClipRow)) ||
        !fits(h.tracks, uint64_t(h.frames) * h.channels, 4) ||
        !fits(h.vertexData, h.vertices, sizeof(SCVertex)) || !fits(h.indexData, h.indices, 4) ||
        !fits(h.partTable, h.parts, sizeof(SCPart)) || !fits(h.paintTable, h.paints, sizeof(SCPaint)) ||
        !fits(h.pixels, uint64_t(h.pictures) * h.side * h.side, 4))
        return false;
    std::memcpy(name, h.name, 32);

    const auto *names = reinterpret_cast<const char *>(body + h.names);
    const auto *rest = reinterpret_cast<const float *>(body + h.rest);
    const auto *lengths = reinterpret_cast<const float *>(body + h.length);
    rig.count = int(h.bones);
    for (int i = 0; i < rig.count; i++) {
        const float *r = rest + i * 16;
        rig.rest[i] = {{{r[0], r[4], r[8]}, {r[1], r[5], r[9]}, {r[2], r[6], r[10]}}, {r[3], r[7], r[11]}, {1, 1, 1}};
        rig.length[i] = std::max(1e-4f, lengths[i]);
    }
    const auto find = [&](const std::string &wanted) {
        for (int i = 0; i < rig.count; i++)
            if (!std::strncmp(names + i * 24, wanted.c_str(), 24))
                return i;
        return -1;
    };
    rig.root = find("Root"), rig.pelvis = find("Pelvis"), rig.spine = find("Spine"), rig.chest = find("Chest");
    rig.neck = find("Neck"), rig.head = find("Head"), rig.jaw = find("Jaw");
    for (int s = 0; s < 2; s++) {
        const std::string side = s ? ".R" : ".L";
        rig.ear[s] = find("Ear" + side), rig.eye[s] = find("Eye" + side), rig.gaze[s] = find("Gaze" + side);
        rig.swirl[s] = find("Swirl" + side), rig.lid[s] = find("Lid" + side);
        rig.arm[s] = find("Arm" + side), rig.forearm[s] = find("Forearm" + side), rig.hand[s] = find("Hand" + side);
        rig.thigh[s] = find("Thigh" + side), rig.shin[s] = find("Shin" + side), rig.hock[s] = find("Hock" + side);
        rig.foot[s] = find("Foot" + side);
    }
    for (int i = 0; i < tailJoints; i++) {
        char key[16];
        std::snprintf(key, sizeof key, "Tail.%02d", i + 1);
        rig.tail[i] = find(key);
    }
    if (rig.chest < 0 || rig.neck < 0 || rig.head < 0)
        return false;

    const auto *rows = reinterpret_cast<const ClipRow *>(body + h.clipTable);
    // Bit zero describes the rig even when reading the short packed header.
    // Legacy files leave the species word zero, including the six dogs.
    dog = (rows[SCIdle].spare[0] & 1u) != 0;
    species = dog ? SCSpeciesDog : SCSpeciesCat;
    const auto family = rows[SCIdle].spare[1];
    if (dog && family == SCSpeciesFox) species = SCSpeciesFox;
    if (!dog && family == SCSpeciesRabbit) species = SCSpeciesRabbit;
    if (dog && family == SCSpeciesRedPanda) species = SCSpeciesRedPanda;
    if (dog && family == SCSpeciesRaccoon) species = SCSpeciesRaccoon;
    if (dog && family == SCSpeciesOtter) species = SCSpeciesOtter;
    if (dog && family == SCSpeciesFerret) species = SCSpeciesFerret;
    if (dog && family >= SCSpeciesSquirrel && family <= SCSpeciesBear)
        species = static_cast<SCSpecies>(family);
    speciesVersion = family != 0 && family == static_cast<uint32_t>(species);
    for (int i = 0; i < SCClipCount; i++) {
        const auto &r = rows[i];
        if (std::strncmp(r.key, sc_clip(i).key, sizeof r.key) || !(r.seconds > 0) || r.frames < 2 ||
            uint64_t(r.first) + r.frames > h.frames)
            return false;
        const char *title = r.title[0] && std::memchr(r.title, 0, sizeof r.title) ? r.title : sc_clip(i).title;
        clips[i] = {r.seconds, int(r.frames), int(r.first), r.loops != 0, r.stride, title};
    }
    tracks = reinterpret_cast<const float *>(body + h.tracks);
    const auto *voice = rows[SCPurr].spare;
    if (species == SCSpeciesCat && voice[0] == SCPurrSampleRate) {
        const uint64_t first = h.tracks + uint64_t(h.frames) * h.channels * sizeof(float);
        if (voice[1] < SCPurrSampleRate || voice[1] > 6 * SCPurrSampleRate ||
            first + uint64_t(voice[1]) * sizeof(int16_t) > h.vertexData)
            return false;
        purr = reinterpret_cast<const int16_t *>(body + first);
        samples = int(voice[1]);
    }

    mesh.name = name;
    mesh.vertices = reinterpret_cast<const SCVertex *>(body + h.vertexData);
    mesh.indices = reinterpret_cast<const uint32_t *>(body + h.indexData);
    mesh.parts = reinterpret_cast<const SCPart *>(body + h.partTable);
    mesh.paints = reinterpret_cast<const SCPaint *>(body + h.paintTable);
    mesh.pictures = body + h.pixels;
    mesh.vertexCount = int(h.vertices), mesh.indexCount = int(h.indices), mesh.partCount = int(h.parts);
    mesh.paintCount = int(h.paints), mesh.pictureCount = int(h.pictures), mesh.pictureSide = int(h.side);
    mesh.boneCount = rig.count;
    for (int i = 0; i < mesh.partCount; i++) {
        const auto &p = mesh.parts[i];
        if (uint64_t(p.first) + p.count > h.indices || p.paint >= h.paints ||
            mesh.paints[p.paint].picture >= h.pictures)
            return false;
    }
    for (int i = 0; i < mesh.indexCount; i++)
        if (mesh.indices[i] >= h.vertices)
            return false;
    std::array<bool, SCBoneLimit> used{};
    for (int i = 0; i < mesh.vertexCount; i++)
        for (int k = 0; k < 4; k++) {
            const auto joint = mesh.vertices[i].bones[k];
            if (joint >= h.bones)
                return false;
            if (mesh.vertices[i].weights[k])
                used[joint] = true;
        }
    for (int i = 0; i < tailJoints; i++)
        if (rig.tail[i] >= 0 && used[rig.tail[i]])
            tailLength = i + 1;
    return true;
}

Pose SCModel::at(int clip, double phase, bool edited) const {
    const auto &c = clips[clip >= 0 && clip < SCClipCount ? clip : 0];
    if (!std::isfinite(phase))
        phase = 0;
    phase = c.loops ? phase - std::floor(phase) : std::clamp(phase, 0., 1.);
    if (clip == SCPurr && species == SCSpeciesCat) {
        Pose p = standing;
        shadow::purrPose(p, *this, phase, 0);
        if (edited && edits) edits->apply(p,clip,phase,c.loops);
        return p;
    }
    const double where = phase * (c.frames - 1);
    const int i = std::min(int(where), c.frames - 2);
    const double f = where - i;
    const float *a = tracks + size_t(c.first + i) * Pose::channels, *b = a + Pose::channels;
    Pose p;
    double *v = p.values();
    if (f < 1e-10 || 1 - f < 1e-10) {
        std::copy_n(f < .5 ? a : b, Pose::channels, v);
    } else {
        // Keep the exact keyed landmarks, with a shared velocity on either
        // side of each key. A harmonic slope stops at a change of direction
        // and stays flat across a hold (especially a planted paw or eyelid).
        // Borrow *differences* across the seam: a complete roll ends at 360°.
        constexpr int n = Pose::channels;
        const size_t seam = size_t(c.frames - 2) * n;
        const float *prev = i ? a - n : c.loops ? a + seam : nullptr;
        const float *next = i + 2 < c.frames ? b + n : c.loops ? b - seam : nullptr;
        const double enter = f * (1 - f) * (1 - f), leave = f * f * (1 - f);
        for (int k = 0; k < n; ++k) {
            const double d = double(b[k]) - a[k];
            if (!d) {
                v[k] = a[k];
                continue;
            }
            const double start = prev ? authored::tangent(double(a[k]) - prev[k], d) : d;
            const double end = next ? authored::tangent(d, double(next[k]) - b[k]) : d;
            v[k] = a[k] + f * d + enter * (start - d) - leave * (end - d);
        }
    }
    wildMotion(p, *this, clip, phase);
    if (edited && edits) edits->apply(p,clip,phase,c.loops);
    return p;
}

void SCModel::study() {
    // Long pendulous ears swing below their pivot. Short folded ears
    // lift around a shorter lever. The creator uses these same attachments.
    double high = 0, low = 10;
    for (int i = 0; i < mesh.vertexCount; ++i) {
        const SCVertex &v = mesh.vertices[i];
        for (int k = 0; k < 4; ++k) {
            if (v.weights[k] < 158 || (v.bones[k] != 7 && v.bones[k] != 12))
                continue;
            high = std::max(high, double(v.position[2]));
            low = std::min(low, double(v.position[2]));
        }
    }
    earCrown = high;
    earDrop = shadow::detail::eased(1.6, 1.13, low);
    earFold = (1 - earDrop) * shadow::detail::eased(2.28, 2.09, high);
    standing = at(SCIdle, 0);
    const double tall = standing.hip.z + standing.offset.z;
    for (int i = 0; i <= 200; i++) {
        const auto p = at(SCWake, i / 200.);
        if (p.hip.z + p.offset.z > .8 * tall) {
            riseAt = std::max(.05, i / 200.);
            break;
        }
    }
    for (int g = 0; g < 2; g++) {
        std::array<double, 4> lo, hi;
        lo.fill(1e9), hi.fill(-1e9);
        for (int i = 0; i < 72; i++) {
            const auto p = at(g ? SCRun : SCWalk, i / 72.);
            for (int k = 0; k < 4; k++) {
                lo[k] = std::min(lo[k], p.legs[k].paw.y);
                hi[k] = std::max(hi[k], p.legs[k].paw.y);
            }
        }
        for (int k = 0; k < 4; k++)
            strideMiddle[g][k] = (lo[k] + hi[k]) / 2;
    }
}

SCModel *sc_model_open(const char *path) {
    return SCModel::open(path).release();
}
SCModel *sc_model_actor(const char *path, int32_t links) {
    if (links < 0 || links > tailJoints) return nullptr;
    auto model = SCModel::open(path);
    if (model && model->tailLength != links) {
        model->tailLength = links;
        model->standing = model->at(SCIdle, 0);
    }
    return model.release();
}
SCModel *sc_model_load_actor(const void *file, uint64_t size, int32_t links) {
    if (!file || size > largest || links < -1 || links > tailJoints ||
        !Packed::isOne(file, size_t(size)))
        return nullptr;
    auto model = SCModel::load(file, size);
    if (model && links >= 0 && model->tailLength != links) {
        model->tailLength = links;
        model->standing = model->at(SCIdle, 0);
    }
    return model.release();
}
int32_t sc_paper_prick_ears(const SCModel *model) {
    return model && model->species == SCSpeciesDog && model->earCrown > 0. && model->earDrop < .5;
}

int32_t sc_tail_joints(const SCModel *model) { return model ? model->tailLength : 0; }
SCSpecies sc_model_species(const SCModel *model) {
    return model ? model->species : SCSpeciesCat;
}
int32_t sc_wait_style(const SCModel *body, int32_t requested, int32_t reduced) {
    if (requested != SCWaitChase && requested != SCWaitSpinner) return SCWaitOff;
    if (reduced) return SCWaitSpinner;
    if (body && body->species == SCSpeciesDog &&
        (!std::strcmp(body->name,"Frankie") || !std::strcmp(body->name,"Pretzel") ||
         !std::strcmp(body->name,"Schnitzel"))) return SCWaitLongDog;
    return requested;
}
int sc_model_is_dog(const SCModel *model) {
    return model && model->dog;
}
int sc_model_is_dog_in(const void *file, uint64_t size) {
    Header h;
    ClipRow idle;
    if (!file || size < sizeof h)
        return -1;
    std::memcpy(&h, file, sizeof h);
    if (Packed::isOne(file, size_t(size)))
        return packedDog(h);
    if (std::memcmp(h.magic, "SHDWCAT1", 8) || h.version != 1 || h.clips != SCClipCount ||
        uint64_t(sizeof h) + h.clipTable + (SCIdle + 1) * sizeof idle > size)
        return -1;
    std::memcpy(&idle, static_cast<const uint8_t *>(file) + sizeof h + h.clipTable + SCIdle * sizeof idle, sizeof idle);
    return std::strncmp(idle.key, "idle", sizeof idle.key) ? -1 : int(idle.spare[0] & 1u);
}
int sc_model_file_is_dog(const char *path) {
    if (!path)
        return -1;
    const std::unique_ptr<FILE, int (*)(FILE *)> file(openFile(path), std::fclose);
    Header h;
    ClipRow idle;
    if (!file || std::fread(&h, sizeof h, 1, file.get()) != 1)
        return -1;
    if (Packed::isOne(&h, sizeof h))
        return packedDog(h);
    if (std::memcmp(h.magic, "SHDWCAT1", 8) || h.version != 1 || h.clips != SCClipCount || h.clipTable > 256 * 1024 * 1024 ||
        std::fseek(file.get(), long(sizeof h + h.clipTable + SCIdle * sizeof idle), SEEK_SET) ||
        std::fread(&idle, sizeof idle, 1, file.get()) != 1 || std::strncmp(idle.key, "idle", sizeof idle.key))
        return -1;
    return int(idle.spare[0] & 1u);
}
int32_t sc_model_purr(const SCModel *model, double speed, int16_t *pcm, int32_t capacity) {
    if (!model || !model->purr)
        return 0;
    speed = std::isfinite(speed) ? std::clamp(speed, .5, 2.) : 1.;
    const int frames = int(std::lround(model->samples / speed));
    if (pcm && capacity >= frames)
        matchBreaths(model->purr, model->samples, pcm, frames);
    return frames;
}
SCClipInfo sc_model_clip(const SCModel *model, int32_t id) {
    auto info = sc_clip(id);
    if (model && id >= 0 && id < SCClipCount)
        info.title = model->clips[id].title;
    if (id == SCPurr && model && model->species == SCSpeciesCat)
        info.title = "Purr and knead";
    if (model)
        if (const char *title = wildTitle(*model, id))
            info.title = title;
    return info;
}
SCModel *sc_model_load(const void *file, uint64_t size) {
    return SCModel::load(file, size).release();
}
int sc_model_page_in(const void *file, uint64_t size, float rgb[3]) {
    Header h;
    if (!file || !rgb || size < sizeof h)
        return 0;
    if (Packed::isOne(file, size_t(size))) {
        Packed p;
        std::memcpy(&p, file, sizeof p);
        return colour(p.page, rgb);
    }
    std::memcpy(&h, file, sizeof h);
    if (std::memcmp(h.magic, "SHDWCAT1", 8) || h.paints > 64 ||
        uint64_t(sizeof h) + h.paintTable + h.paints * sizeof(SCPaint) > size)
        return 0;
    for (uint32_t i = 0; i < h.paints; i++) {
        SCPaint p;
        std::memcpy(&p, static_cast<const uint8_t *>(file) + sizeof h + h.paintTable + i * sizeof p, sizeof p);
        if (p.kind == SCPaintPage)
            return colour(p.colour, rgb);
    }
    return 0;
}
void sc_model_close(SCModel *m) {
    delete m;
}
int sc_model_page(const char *path, float rgb[3]) {
    if (!path || !rgb)
        return 0;
    const std::unique_ptr<FILE, int (*)(FILE *)> f(openFile(path), std::fclose);
    Header h;
    if (!f || std::fread(&h, sizeof h, 1, f.get()) != 1)
        return 0;
    if (Packed::isOne(&h, sizeof h)) {
        Packed p;
        std::memcpy(&p, &h, sizeof p);
        return colour(p.page, rgb);
    }
    if (std::memcmp(h.magic, "SHDWCAT1", 8) || h.paints > 64 ||
        std::fseek(f.get(), long(sizeof h + h.paintTable), SEEK_SET))
        return 0;
    for (uint32_t i = 0; i < h.paints; i++) {
        SCPaint p;
        if (std::fread(&p, sizeof p, 1, f.get()) != 1)
            return 0;
        if (p.kind == SCPaintPage)
            return colour(p.colour, rgb);
    }
    return 0;
}
SCMesh sc_model_mesh(const SCModel *m) {
    return m ? m->mesh : SCMesh{};
}
uint32_t sc_model_ink(const SCModel *m) {
    // Sample the upper back once at paint setup. Quantize to find the main
    // coat without blending its darker markings into the lighter fur.
    constexpr uint32_t black = 0x191625;
    if (!m || !m->mesh.partCount)
        return black;
    const auto &mesh = m->mesh;
    const auto part = mesh.parts[0];
    if (mesh.paints[part.paint].kind != SCPaintDyed)
        return black;
    unsigned histogram[512]{}, peak = 0;
    uint32_t result = black;
    for (uint32_t i = 0; i < part.count; i += 1 + part.count / 1024) {
        const auto &v = mesh.vertices[mesh.indices[part.first + i]];
        if (v.position[2] < .9 || v.position[1] < 0 || v.position[1] > .8 ||
            !(v.uv[0] >= 0 && v.uv[0] <= 65535 && v.uv[1] >= 0 && v.uv[1] <= 255))
            continue;
        const uint32_t dye = (uint32_t(v.uv[0]) << 8) | uint32_t(v.uv[1]);
        const uint32_t group = ((dye >> 21) << 6) | (((dye >> 13) & 7) << 3) | ((dye >> 5) & 7);
        if (++histogram[group] > peak) {
            peak = histogram[group];
            result = dye;
        }
    }
    return result;
}
