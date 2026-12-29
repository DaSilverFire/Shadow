#pragma once
#include "Base.hpp"
#include <optional>

namespace win {
enum class RoomGame { None, Bubbles, Toss, Find, Bells, Stars, Post };
inline constexpr std::array roomGames{RoomGame::Bubbles, RoomGame::Toss,  RoomGame::Find,
                                      RoomGame::Bells,   RoomGame::Stars, RoomGame::Post};
struct Round;

// One local score per game. Zero is a perfect round of Bells or Stars.
// Use only the profile key supplied by Prefs, including in Room Preview.
class PlayRecords {
  public:
    std::optional<int> best(RoomGame game) const {
        return size_t(game) < scores.size() ? scores[size_t(game)] : std::nullopt;
    }
    bool record(const Round &);
    void load(HKEY root) {
        for (const auto game : roomGames)
            scores[size_t(game)] = read(root, game);
    }
    void save(HKEY root) const {
        if (!root)
            return;
        for (const auto game : roomGames) {
            const auto score = best(game);
            if (!score)
                continue;
            // A stale copy must not erase another game's result or replace a faster time.
            if (const auto old = read(root, game); old && *old <= *score)
                continue;
            const DWORD n = DWORD(*score);
            RegSetValueExW(root, key[size_t(game)], 0, REG_DWORD, reinterpret_cast<const BYTE *>(&n),
                           sizeof n);
        }
    }

  private:
    static constexpr const wchar_t *key[] = {L"",
                                             L"Play.Best.v1.Bubbles",
                                             L"Play.Best.v1.Toss",
                                             L"Play.Best.v1.Find",
                                             L"Play.Best.v1.Bells",
                                             L"Play.Best.v1.Stars",
                                             L"Play.Best.v1.Post"};
    static_assert(std::size(key) == roomGames.size() + 1);
    std::array<std::optional<int>, std::size(key)> scores{};
    static std::optional<int> read(HKEY root, RoomGame game) {
        DWORD n = 0, size = sizeof n;
        if (!root ||
            RegGetValueW(root, nullptr, key[size_t(game)], RRF_RT_REG_DWORD, nullptr, &n, &size) !=
                ERROR_SUCCESS ||
            size != sizeof n || n > INT_MAX)
            return {};
        if (!n && game != RoomGame::Stars && game != RoomGame::Bells)
            return {};
        return int(n);
    }
};
} // namespace win
