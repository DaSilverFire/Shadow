#pragma once
#include "World.hpp"
#include <algorithm>
#include <array>
#include <optional>

namespace win {
// An app is never inferred from a game name. A full selected application
// identity and a separate choice of Automatic are required for analysis.
struct GameTempo {
    wstring name;
    int bpm = 120;
    bool automatic = false;
    bool operator==(const GameTempo &) const = default;

    bool valid() const {
        return !name.empty() && name.size() <= 500 && name.find_first_of(L"\t\n\r") == wstring::npos &&
               name.find(L'\0') == wstring::npos && bpm >= 60 && bpm <= 240;
    }
    wstring record() const {
        return (automatic ? L"A|" : L"M|") + std::to_wstring(bpm) + L"|" + name;
    }
    static std::optional<GameTempo> parse(const wstring &record) {
        const auto end = record.find(L'|', 2);
        if (end < 4 || end > 5 || (record[0] != L'A' && record[0] != L'M') || record[1] != L'|')
            return {};
        int value = 0;
        for (size_t i = 2; i < end; ++i) {
            if (record[i] < L'0' || record[i] > L'9') return {};
            value = 10 * value + int(record[i] - L'0');
        }
        GameTempo result{record.substr(end + 1), value, record[0] == L'A'};
        return result.valid() && result.record() == record ? std::optional(result) : std::nullopt;
    }
};

struct RhythmGames {
    static constexpr size_t limit = 64;
    std::map<wstring, GameTempo> rules;
    // Suggestions only affect the sort order of a user-opened picker.
    // Authorization always uses the entire selected identity below.
    static int suggestion(const wstring &id, const wstring &label) {
        const auto rank = [](const wstring &text) {
            wstring key;
            for (auto c : text) {
                if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
                if (c >= L'a' && c <= L'z') key += c;
            }
            if (key.ends_with(L"exe")) key.resize(key.size() - 3);
            if (key == L"osu" || key == L"osulazer") return 0;
            if (key == L"fridaynightfunkin" || key == L"funkin" || key == L"fnf") return 1;
            if (key == L"adanceoffireandice" || key == L"adofai") return 2;
            if (key == L"bitsbops" || key == L"bitsandbops") return 3;
            return 4;
        };
        const auto split = id.starts_with(L"app:") ? id.find_last_of(L'!') : id.find_last_of(L'\\');
        return std::min(rank(label), rank(id.substr(split + 1)));
    }
    bool operator==(const RhythmGames &) const = default;
    bool add(const wstring &identity, const wstring &name) {
        GameTempo rule{name};
        return rules.size() < limit && Program::validId(identity) && rule.valid() &&
               rules.emplace(identity, rule).second;
    }
    const GameTempo *find(const Program &front) const {
        if (rules.empty() || !front.window || !front.process || front.process == GetCurrentProcessId() ||
            front.exe.empty() || front.exe == L"applicationframehost.exe")
            return nullptr;
        const auto it = rules.find(front.identity());
        return it != rules.end() && it->second.valid() ? &it->second : nullptr;
    }
};

// Only the local Tap tempo button supplies these timestamps.
struct TempoTaps {
    double last = -1;
    std::array<double, 6> intervals{};
    int count = 0;
    int tap(double now) {
        if (!std::isfinite(now)) return 0;
        const double gap = now - last;
        if (last < 0 || gap < 0 || gap > 1.05) {
            last = now;
            count = 0;
            return 0;
        }
        if (gap < .235) return 0;
        last = now;
        if (count == int(intervals.size())) {
            std::move(intervals.begin() + 1, intervals.end(), intervals.begin());
            --count;
        }
        intervals[count++] = gap;
        auto sorted = intervals;
        for (int i = 1; i < count; ++i)
            for (int j = i; j > 0 && sorted[j - 1] > sorted[j]; --j)
                std::swap(sorted[j - 1], sorted[j]);
        const auto median = (sorted[(count - 1) / 2] + sorted[count / 2]) * .5;
        return std::clamp(int(std::lround(60. / median)), 60, 240);
    }
};

struct Dance {
    double mix = 0;
    static SCBeat manual(int bpm, double elapsed) {
        if (bpm < 60 || bpm > 240 || !std::isfinite(elapsed) || elapsed < 0) return {};
        const double step = elapsed * (bpm / 120.);
        return {step - std::floor(step), 1., double(bpm)};
    }
    static bool mobile(int clip) {
        return clip == SCWalk || clip == SCTrot || clip == SCTiptoe;
    }
    static bool canDance(int clip) {
        return mobile(clip) || clip == SCIdle || clip == SCGroove || clip == SCSit;
    }
    // Work on a copy of the completed pose, never the companion's input,
    // speed, screen anchor, pointer or simulation clock.
    void pose(const SCModel *model, SCBeat beat, SCPortrait &p, SCOutput &frame, double elapsed,
              bool busy, bool walking = false) {
        if (beat.strength > .01) {
            frame.breath = frame.beat = 0;
            frame.nextTick = std::min(frame.nextTick, 1. / 60);
        }
        if (!model || !canDance(frame.clip) || beat.strength <= .01 || p.reaction || frame.holding ||
            p.impactAlpha > 0 || p.desk > 0) {
            mix = 0;
            return;
        }
        const double target = busy ? 0. : walking || mobile(frame.clip) ? .22 : 1.;
        mix += (target - mix) * (1 - std::exp(-std::clamp(elapsed, 0., .1) / (target > mix ? .16 : .065)));
        if (mix < .002) mix = 0;
        if (mix > 0) sc_rhythm_pose(model, beat, mix, &p);
    }
};
} // namespace win
