#pragma once
// A pet as he comes in the apps: less than a third of his file. script/pack.py makes it. His
// movements, points and triangles are tables of numbers that differ little from one row to the
// next. So they are kept as differences, all the first bytes of a column together, then all the
// second ones, and the result is compressed. Both apps open him by themselves.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#ifdef __APPLE__
#include <compression.h>
// The engine gets built in a good many places, and none of them has to know that it needs this.
__asm__(".linker_option \"-lcompression\"");
#endif
#ifndef _WIN32
#include <sys/mman.h>
#endif

namespace shadow {
struct Packed {
    enum Method : uint32_t { Lzfse = 1, Deflate = 2 }; // the first is quicker, and only macOS has it
    struct Table {
        uint32_t at, columns, rows; // where it is in his file, in bytes, and how many numbers it has
    };
    char magic[8]; // SHDWPACK
    uint32_t size, method; // with one more bit for a dog
    float page[3]; // the colour of his pages, which is wanted without him. Below 0 if he has none
    Table tables[3]; // in the order they lie in. Those without rows don't count

    uint32_t how() const { return method & 0xffff; }
    bool isDog() const { return method >> 16 & 1; } // wanted without him as well
    static bool isOne(const void *file, size_t size) {
        return size > sizeof(Packed) && !std::memcmp(file, "SHDWPACK", 8);
    }
};
static_assert(sizeof(Packed) == 64);

/// Memory for a moment. On a Mac what is given back by free() may stay around for a long time.
class Scratch {
  public:
    explicit Scratch(size_t n) : size(n) {
#ifdef _WIN32
        data = new (std::nothrow) uint8_t[n];
#else
        void *p = mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        data = p == MAP_FAILED ? nullptr : static_cast<uint8_t *>(p);
#endif
    }
    ~Scratch() {
#ifdef _WIN32
        delete[] data;
#else
        if (data)
            munmap(data, size);
#endif
    }
    Scratch(const Scratch &) = delete;
    uint8_t *data = nullptr;
    const size_t size;
};

/// Opens a plain deflate stream, as in RFC 1951. False if anything about it is wrong, or if it
/// doesn't hold exactly as much as there is room for.
class Inflate {
  public:
    static bool run(const uint8_t *from, size_t size, uint8_t *to, size_t room) {
        Inflate one(from, size, to, room);
        return one.all() && one.out == one.stop;
    }

  private:
    const uint8_t *in, *const end;
    uint8_t *const first, *out, *const stop;
    uint64_t bits = 0;
    int have = 0;
    Inflate(const uint8_t *from, size_t size, uint8_t *to, size_t room)
        : in(from), end(from + size), first(to), out(to), stop(to + room) {}

    void fill() {
        if (end - in >= 8) {
            uint64_t next;
            std::memcpy(&next, in, 8); // both kinds of processor have the lowest byte first
            bits |= next << have;
            in += (63 - have) >> 3;
            have |= 56;
        } else
            while (have <= 56 && in < end)
                bits |= uint64_t(*in++) << have, have += 8;
    }
    bool take(int n, uint32_t &value) {
        if (have < n)
            fill();
        if (have < n)
            return false;
        value = uint32_t(bits & ((uint64_t(1) << n) - 1));
        bits >>= n, have -= n;
        return true;
    }

    struct Code {
        static constexpr int quick = 10;
        std::array<uint16_t, 1 << quick> table; // the symbol, and in the last four bits how long its code is
        std::array<uint16_t, 16> count;
        std::array<uint16_t, 288> symbol; // in the order of their codes
        bool build(const uint8_t *lengths, int n) {
            count.fill(0), table.fill(0);
            for (int i = 0; i < n; i++)
                count[lengths[i]]++;
            count[0] = 0;
            int left = 1;
            std::array<uint16_t, 16> next{}, code{};
            for (int l = 1; l < 16; l++) {
                left = left * 2 - count[size_t(l)];
                if (left < 0)
                    return false;
                next[size_t(l)] = uint16_t(l > 1 ? next[size_t(l - 1)] + count[size_t(l - 1)] : 0);
                code[size_t(l)] = uint16_t((code[size_t(l - 1)] + count[size_t(l - 1)]) << 1);
            }
            for (int i = 0; i < n; i++) {
                const int l = lengths[i];
                if (!l)
                    continue;
                symbol[next[size_t(l)]++] = uint16_t(i);
                uint32_t c = code[size_t(l)]++, turned = 0;
                if (l > quick)
                    continue;
                for (int b = 0; b < l; b++, c >>= 1)
                    turned = turned << 1 | (c & 1); // codes come with their highest bit first
                for (uint32_t t = turned; t < table.size(); t += 1u << l)
                    table[t] = uint16_t(i << 4 | l);
            }
            return true;
        }
    };
    /// -1 if there is no such code. There have to be 15 bits, unless this is the end.
    int read(const Code &c) {
        if (const uint16_t e = c.table[bits & ((1u << Code::quick) - 1)]) {
            const int l = e & 15;
            bits >>= l, have -= l;
            return e >> 4;
        }
        int code = 0, least = 0, index = 0;
        for (int l = 1; l < 16; l++) {
            code |= int(bits >> (l - 1) & 1);
            const int n = c.count[size_t(l)];
            if (code - n < least) {
                bits >>= l, have -= l;
                return c.symbol[size_t(index + code - least)];
            }
            index += n, least = (least + n) << 1, code <<= 1;
        }
        return -1;
    }
    bool block(const Code &letters, const Code &ways) {
        static constexpr uint16_t length[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static constexpr uint8_t lengthMore[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                   2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static constexpr uint16_t way[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                             193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static constexpr uint8_t wayMore[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                                6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        for (;;) {
            if (have < 48) // enough for a length and a way back, whatever they are
                fill();
            const int s = read(letters);
            if (s < 0 || have < 0)
                return false;
            if (s < 256) {
                if (out == stop)
                    return false;
                *out++ = uint8_t(s);
                continue;
            }
            if (s == 256)
                return true;
            uint32_t more = 0, further = 0;
            if (s > 285 || !take(lengthMore[s - 257], more))
                return false;
            const size_t n = length[s - 257] + more;
            const int w = read(ways);
            if (w < 0 || w > 29 || have < 0 || !take(wayMore[w], further))
                return false;
            const size_t back = way[w] + further;
            if (back > size_t(out - first) || n > size_t(stop - out))
                return false;
            const uint8_t *from = out - back;
            if (back >= n)
                std::memcpy(out, from, n);
            else if (back == 1)
                std::memset(out, *from, n);
            else
                for (size_t i = 0; i < n; i++)
                    out[i] = from[i];
            out += n;
        }
    }
    bool stored() {
        bits >>= have & 7, have &= ~7;
        uint32_t n = 0, check = 0;
        if (!take(16, n) || !take(16, check) || n != (check ^ 0xffff) || n > size_t(stop - out))
            return false;
        for (; n && have; n--, bits >>= 8, have -= 8)
            *out++ = uint8_t(bits);
        bits = 0;
        if (n > size_t(end - in))
            return false;
        std::memcpy(out, in, n);
        out += n, in += n;
        return true;
    }
    bool all() {
        std::array<uint8_t, 320> lengths{};
        Code letters, ways;
        for (uint32_t last = 0; !last;) {
            uint32_t kind = 0;
            if (!take(1, last) || !take(2, kind) || kind == 3)
                return false;
            if (kind == 0) {
                if (!stored())
                    return false;
                continue;
            }
            if (kind == 1) {
                for (size_t i = 0; i < 288; i++)
                    lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                letters.build(lengths.data(), 288);
                std::fill_n(lengths.begin(), 30, uint8_t(5));
                ways.build(lengths.data(), 30);
            } else {
                static constexpr uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                uint32_t a = 0, b = 0, c = 0;
                if (!take(5, a) || !take(5, b) || !take(4, c) || a > 29 || b > 29)
                    return false;
                const int some = int(a) + 257, others = int(b) + 1;
                lengths.fill(0);
                for (uint32_t i = 0; i < c + 4; i++) {
                    uint32_t l = 0;
                    if (!take(3, l))
                        return false;
                    lengths[order[i]] = uint8_t(l);
                }
                if (!letters.build(lengths.data(), 19))
                    return false;
                lengths.fill(0);
                for (int i = 0; i < some + others;) {
                    if (have < 32)
                        fill();
                    const int s = read(letters);
                    if (s < 0 || have < 0)
                        return false;
                    if (s < 16) {
                        lengths[size_t(i++)] = uint8_t(s);
                        continue;
                    }
                    uint32_t n = 0;
                    if ((s == 16 && !i) || !take(s == 16 ? 2 : s == 17 ? 3 : 7, n))
                        return false;
                    n += s == 18 ? 11 : 3;
                    if (i + int(n) > some + others)
                        return false;
                    const uint8_t l = s == 16 ? lengths[size_t(i - 1)] : 0;
                    while (n--)
                        lengths[size_t(i++)] = l;
                }
                if (!lengths[256] || !ways.build(lengths.data() + some, others) || !letters.build(lengths.data(), some))
                    return false;
            }
            if (!block(letters, ways))
                return false;
        }
        return true;
    }
};

/// All of his file, the way it was, into `to`, which has room for `size` bytes. What comes out is
/// checked by whoever reads it.
inline bool unpack(const Packed &p, const uint8_t *from, size_t much, uint8_t *to) {
    const Scratch sorted(p.size);
    if (!sorted.data)
        return false;
    if (p.how() == Packed::Deflate) {
        if (!Inflate::run(from, much, sorted.data, p.size))
            return false;
#ifdef __APPLE__
    } else if (p.how() == Packed::Lzfse) {
        if (compression_decode_buffer(sorted.data, p.size, from, much, nullptr, COMPRESSION_LZFSE) != p.size)
            return false;
#endif
    } else
        return false;
    size_t done = 0;
    for (const auto &t : p.tables) {
        const uint64_t bytes = uint64_t(t.columns) * t.rows * 4;
        if (!bytes)
            continue;
        if (t.at < done || t.at > p.size || bytes > p.size - t.at)
            return false;
        std::memcpy(to + done, sorted.data + done, t.at - done);
        const uint8_t *next = sorted.data + t.at;
        for (uint32_t c = 0; c < t.columns; c++) {
            const uint8_t *const a = next, *const b = a + t.rows, *const d = b + t.rows, *const e = d + t.rows;
            next = e + t.rows;
            uint8_t *at = to + t.at + size_t(c) * 4;
            uint32_t v = 0;
            for (uint32_t r = 0; r < t.rows; r++, at += size_t(t.columns) * 4) {
                v += uint32_t(a[r]) | uint32_t(b[r]) << 8 | uint32_t(d[r]) << 16 | uint32_t(e[r]) << 24;
                std::memcpy(at, &v, 4);
            }
        }
        done = t.at + size_t(bytes);
    }
    std::memcpy(to + done, sorted.data + done, p.size - done);
    return true;
}
} // namespace shadow
