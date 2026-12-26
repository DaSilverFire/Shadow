#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mutex>
#include <memory>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#endif

namespace {
#include "Clips.inc"
// What only the live cat does. The last column is what a player of sheets shows instead.
struct Extra {
    SCClipInfo info;
    int instead;
};
static constexpr Extra extras[] = {
    {{"yawn", "Yawn", "Rest", 2.4, 58, 32, -1, 0}, SCSit},
    {{"scratch", "Scratch an ear", "Rest", 2.6, 62, 32, -1, 0}, SCGroom},
    {{"tail", "Chase his tail", "Everyday", 4.6, 110, 32, -1, 0}, SCPurr},
    {{"knead", "Make biscuits", "Rest", 3.8, 91, 32, -1, 0}, SCSit},
    {{"dream", "Dream", "Rest", 3.4, 82, 32, -1, 0}, SCSleep},
    {{"belly", "Belly up", "Rest", 9., 216, 32, -1, 0}, SCSleep},
    {{"resettle", "Turn over", "Rest", 3.8, 91, 32, -1, 0}, SCSleep},
    {{"stalk", "Stalk", "Reactions", .9, 22, 32, -1, 1}, SCIdle},
    {{"pounce", "Pounce", "Reactions", .62, 15, 32, -1, 0}, SCRun},
    {{"type", "Type along", "Reactions", .6, 14, 32, -1, 1}, SCSit},
    {{"groove", "Bob to music", "Reactions", 1.16, 28, 32, -1, 1}, SCSit},
    {{"perk", "Perk up", "Reactions", 1.5, 36, 32, -1, 0}, SCIdle},
    {{"eat", "Eat", "Play", .9, 22, 32, -1, 1}, SCSit},
    {{"yum", "Lick his lips", "Play", 1.2, 29, 32, -1, 0}, SCSit},
    {{"leap", "Leap", "Play", .8, 19, 32, -1, 0}, SCRun},
    {{"peek", "Peek out", "Play", 4., 96, 32, -1, 1}, SCSit},
    {{"trip", "Trip", "Reactions", 3.7, 89, 32, -1, 0}, SCSpin},
    {{"teeter", "Teeter", "Reactions", 3.8, 91, 32, -1, 0}, SCSpin},
    {{"coin", "Coin", "Reactions", 3.8, 91, 32, -1, 0}, SCSpin},
    {{"copter", "Take off", "Reactions", 3.9, 94, 32, -1, 0}, SCSpin},
    {{"timber", "Timber", "Reactions", 3.8, 91, 32, -1, 0}, SCSpin},
    {{"puff", "Puff up", "Reactions", 2.2, 53, 32, -1, 0}, SCStretch},
    {{"tiny", "Get tiny", "Reactions", 1.9, 46, 32, -1, 0}, SCSit},
    {{"rear", "Reach up", "Reactions", 2., 48, 32, -1, 0}, SCStretch},
    {{"duck", "Duck", "Reactions", 2.5, 60, 32, -1, 0}, SCLie},
    {{"huddle", "Huddle up", "Reactions", 2.1, 51, 32, -1, 0}, SCCurl},
    {{"star", "Star jump", "Reactions", 2.1, 51, 32, -1, 0}, SCStretch},
    {{"boop", "Come close", "Reactions", 1.7, 41, 32, -1, 0}, SCListen},
    {{"wonder", "Wonder", "Reactions", 2.1, 51, 32, -1, 0}, SCListen},
};
constexpr int sheets = int(std::size(clips));
static_assert(sheets + std::size(extras) == SCClipCount);
static_assert(sizeof(SCRegion) == 16);
constexpr int mod32(int n) {
    return (n % 32 + 32) % 32;
}
bool valid(int n) {
    return n >= 0 && n < SCClipCount;
}
} // namespace

int32_t sc_clip_count() {
    return SCClipCount;
}
int32_t sc_sheet_count() {
    return sheets;
}
SCClipInfo sc_clip(int32_t id) {
    return !valid(id) ? clips[0] : id < sheets ? clips[id] : extras[id - sheets].info;
}
int32_t sc_frame(int32_t id, double phase) {
    auto c = sc_clip(id);
    if (!std::isfinite(phase))
        return 0;
    if (c.loops)
        phase -= std::floor(phase);
    return std::clamp(int(std::clamp(phase, 0., 1.) * c.frames), 0, c.frames - 1);
}
int32_t sc_sprite(int32_t id, int32_t h, int32_t frame) {
    if (!valid(id))
        return -1;
    const auto c = sc_clip(id);
    if (frame < 0 || frame >= c.frames)
        return -1;
    if (id >= sheets) {
        const int other = extras[id - sheets].instead;
        return sc_sprite(other, h, frame * clips[other].frames / c.frames);
    }
    const int stride = 32 / c.headings;
    return c.offset + (mod32(mod32(h) + stride / 2) / stride) * c.frames + frame;
}
double sc_pivot_y() {
    return pivotY;
}
int32_t sc_tile_side() {
    return tileSide;
}
int32_t sc_sprite_count() {
    return spriteCount;
}
double sc_tile_for_size(double size) {
    return 1.54 * size;
}
SCPoint sc_tile_origin(SCPoint p, double side) {
    return {p.x - side * .5, p.y - side * pivotY};
}
int32_t sc_display_at(SCPoint p, const SCDisplay *monitors, int32_t count) {
    if (!monitors || count <= 0)
        return -1;
    int closest = -1;
    double distance = std::numeric_limits<double>::max();
    for (int i = 0; i < count; i++) {
        auto m = monitors[i];
        if (!(m.width > 0 && m.height > 0))
            continue;
        auto r = m.left + m.width, b = m.top + m.height;
        if (p.x >= m.left && p.x < r && p.y >= m.top && p.y < b)
            return i;
        const double d = std::hypot(p.x - std::clamp(p.x, m.left, r), p.y - std::clamp(p.y, m.top, b));
        if (d < distance) {
            closest = i;
            distance = d;
        }
    }
    return closest;
}

SCDisplay sc_cursor_bounds(SCPoint point, SCDisplay display, const SCDisplay *displays, int32_t count) {
    if (!displays || count < 2)
        return display;
    double left = display.left, top = display.top;
    double right = left + display.width, bottom = top + display.height;
    for (int pass = 0; pass < count; pass++) {
        bool extended = false;
        for (int index = 0; index < count; index++) {
            auto d = displays[index];
            if (!(d.width > 0 && d.height > 0))
                continue;
            double r = d.left + d.width, b = d.top + d.height;
            if (point.y >= d.top && point.y < b && d.left <= right && r >= left) {
                if (d.left < left) {
                    left = d.left;
                    extended = true;
                }
                if (r > right) {
                    right = r;
                    extended = true;
                }
            }
            if (point.x >= d.left && point.x < r && d.top <= bottom && b >= top) {
                if (d.top < top) {
                    top = d.top;
                    extended = true;
                }
                if (b > bottom) {
                    bottom = b;
                    extended = true;
                }
            }
        }
        if (!extended)
            break;
    }
    return {left, top, right - left, bottom - top};
}

struct SCSprites {
    FILE *file = nullptr;
    mutable std::mutex io;
    std::array<SCRegion, spriteCount> regions{};
    ~SCSprites() {
        if (file)
            std::fclose(file);
    }
};

SCSprites *sc_open(const char *path) {
    if (!path || !*path)
        return nullptr;
    auto a = std::make_unique<SCSprites>();
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
    if (!n)
        return nullptr;
    std::wstring wide(n, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide.data(), n))
        return nullptr;
    a->file = _wfopen(wide.c_str(), L"rb");
#else
    a->file = std::fopen(path, "rb");
#endif
    auto f = a->file;
    if (!f || std::fseek(f, 0, SEEK_END) != 0)
        return nullptr;
    auto fileBytes = std::ftell(f);
    if (fileBytes < 24 || std::fseek(f, 0, SEEK_SET) != 0)
        return nullptr;
    struct Header {
        char magic[8];
        uint32_t count, side, stride, checksum;
    } head{};
    static_assert(sizeof(Header) == 24);
    if (fread(&head, sizeof(head), 1, f) != 1 || std::memcmp(head.magic, "SHDWSPR1", 8) ||
        head.count != spriteCount || head.side != tileSide || head.stride != sizeof(SCRegion) ||
        head.checksum != manifestChecksum)
        return nullptr;
    if (fread(a->regions.data(), sizeof(SCRegion), spriteCount, f) != spriteCount)
        return nullptr;
    uint64_t prev = sizeof(head) + sizeof(SCRegion) * spriteCount;
    for (const auto &e : a->regions) {
        if (e.offset != prev || !e.width || !e.height || e.x + e.width > tileSide ||
            e.y + e.height > tileSide || e.bytes < 33 || e.bytes > tileSide * tileSide * 5)
            return nullptr;
        prev += e.bytes;
        if (prev > uint64_t(fileBytes))
            return nullptr;
    }
    return prev == uint64_t(fileBytes) ? a.release() : nullptr;
}
void sc_release(SCSprites *a) {
    delete a;
}
SCRegion sc_region(const SCSprites *a, int32_t id) {
    return a && id >= 0 && unsigned(id) < spriteCount ? a->regions[id] : SCRegion{};
}
int sc_read(const SCSprites *a, int32_t id, void *buffer, uint32_t cap) {
    const auto e = sc_region(a, id);
    if (!a || !buffer || !e.bytes || cap < e.bytes)
        return 0;
    std::lock_guard<std::mutex> guard(a->io);
    if (std::fseek(a->file, long(e.offset), SEEK_SET) || fread(buffer, 1, e.bytes, a->file) != e.bytes)
        return 0;
    // Check the PNG signature and dimensions before dispatching to ImageIO/WIC.
    const auto bytes = static_cast<const unsigned char *>(buffer);
    auto be = [bytes](int i) {
        return uint32_t(bytes[i]) << 24 | uint32_t(bytes[i + 1]) << 16 | uint32_t(bytes[i + 2]) << 8 |
               bytes[i + 3];
    };
    return !std::memcmp(bytes, "\211PNG\r\n\032\n", 8) && be(16) == e.width && be(20) == e.height;
}
