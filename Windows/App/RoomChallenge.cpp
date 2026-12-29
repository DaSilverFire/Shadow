#include "RoomChallenge.hpp"

namespace win {
namespace {
int otherLane(int i, std::mt19937 &rng) {
    return (i + std::uniform_int_distribution<int>(1, 2)(rng)) % 3;
}
constexpr unsigned bed(std::initializer_list<int> cells) {
    unsigned mask = 0;
    for (int cell : cells)
        mask |= 1u << cell;
    return mask;
}
} // namespace

RoomChallenge::Map RoomChallenge::Map::reflected() const {
    auto flip = [](int cell) { return 5 * (cell / 5) + 4 - cell % 5; };
    unsigned reflected = 0;
    for (int i = 0; i < 15; ++i)
        if (flowers & (1u << i))
            reflected |= 1u << flip(i);
    return {flip(start), flip(letter), flip(box), reflected};
}

RoomChallenge::RoomChallenge(RoomGame kind, std::mt19937 &rng) : game(kind) {
    if (game == RoomGame::Bells) {
        bells.tune[0] = std::uniform_int_distribution<int>(0, 2)(rng);
        extend(rng);
    } else if (game == RoomGame::Stars) {
        stars.lucky = otherLane(stars.lane, rng);
    } else if (game == RoomGame::Post) {
        static constexpr Map gardens[] = {
            {0, 11, 4, bed({6, 8})},
            {14, 3, 12, bed({4, 6, 7, 13})},
            {2, 4, 10, bed({3, 6, 8, 11})},
        };
        for (size_t i = 0; i < post.route.size(); ++i)
            post.route[i] = std::bernoulli_distribution{}(rng) ? gardens[i] : gardens[i].reflected();
        post.cell = map().start;
    }
}

bool RoomChallenge::animating(bool reduced) const {
    if (game == RoomGame::Bells)
        return !bells.response || bells.age < .55;
    if (game == RoomGame::Stars)
        return stars.rest > 0 || (stars.started && !reduced);
    return post.wait > 0 || !reduced;
}

Spot RoomChallenge::guide(GameBoard board) const {
    if (game == RoomGame::Bells)
        return board.lane(bells.lane) + Spot{0, std::min(board.ceiling() * .27, 56 * board.scale())};
    if (game == RoomGame::Stars)
        return board.lane(stars.lane) + Spot{0, std::min(board.ceiling() * .26, 39 * board.scale())};
    return board.stone(post.cell);
}

GameHint RoomChallenge::hint(bool reduced) const {
    if (game == RoomGame::Bells) {
        GameHint h{L"Watch the bells", bells.lit(), bells.response};
        if (bells.nextVerse)
            h.words = L"Lovely! One more note…";
        else if (bells.mistake)
            h.words = L"Listen again";
        else if (bells.response)
            h.words = L"Your turn · " + std::to_wstring(bells.cursor + 1) + L" of " +
                      std::to_wstring(bells.count);
        else if (h.pressed >= 0)
            h.words = L"Watch · " + std::to_wstring(h.pressed + 1) + L" " + notes[h.pressed];
        return h;
    }
    if (game == RoomGame::Stars) {
        GameHint h{L"Catch stars, avoid rain", stars.lane, stars.rest <= 0};
        if (!h.ready)
            h.words = stars.missed ? L"Just missed!" : L"Caught it!";
        else if (reduced || !stars.started)
            h.words = L"Pick the star · lane " + std::to_wstring(stars.lucky + 1);
        return h;
    }
    return {post.pending    ? L"Delivered!"
            : post.carrying ? L"Walk to the mailbox"
                            : L"Walk to the letter",
            post.wait > 0 ? post.lastMove : -1, !post.pending};
}

bool RoomChallenge::canStep(int direction) const {
    if (game != RoomGame::Post || post.pending || direction < 0 || direction >= 4)
        return false;
    const int next = post.cell + steps[direction];
    return next >= 0 && next < 15 && std::abs(next % 5 - post.cell % 5) <= 1 && !flower(next);
}

std::optional<int> RoomChallenge::key(GameBoard board, Spot p, const Input &in, bool reduced) const {
    const bool down = in.pressed & SCPrimary;
    // A paint tick never supplies input. In particular a stationary pointer
    // must not undo a player's keyboard selection in Star Catch.
    const bool move = in.movedAt >= 0 && !in.pressed;
    auto inside = [&](Spot q, double x, double y) {
        return std::abs(q.x - p.x) < x && std::abs(q.y - p.y) < y;
    };
    if (game == RoomGame::Bells && down) {
        const int i = board.nearest(p.x);
        if (inside(board.lane(i), 48 * board.scale(), 44 * board.scale()))
            return i;
    } else if (game == RoomGame::Stars &&
               (down || (!reduced && move && !(in.held & ~uint32_t(SCPrimary))))) {
        return board.nearest(p.x);
    } else if (game == RoomGame::Post && (down || (move && (in.held & SCPrimary)))) {
        for (int i = 0; i < 4; ++i)
            if (canStep(i) &&
                inside(board.stone(post.cell + steps[i]), board.strideX() * .5, board.strideY() * .5))
                return i;
    }
    return {};
}

void RoomChallenge::extend(std::mt19937 &rng) {
    if (bells.count >= int(bells.tune.size()))
        return;
    bells.tune[bells.count] = otherLane(bells.tune[bells.count - 1], rng);
    ++bells.count;
}

GameBeat RoomChallenge::ring(int i) {
    static constexpr Noise notes[] = {Noise::Tonic, Noise::Third, Noise::Fifth};
    bells.age = 0;
    bells.lane = i;
    return {notes[i]};
}

GameBeat RoomChallenge::finishFall(GameBoard board) {
    stars.missed = stars.lane != stars.lucky;
    stars.rest = .55;
    if (stars.missed) {
        // Restart only on new input. An unattended game can miss once.
        stars.started = false;
        return {stars.lane == stars.rain ? Noise::Bubble : Noise::LowPing, true};
    }
    return {Noise::Twinkle, false, board.lane(stars.lane)};
}

GameBeat RoomChallenge::choose(int i, GameBoard board, bool reduced) {
    if (game == RoomGame::Bells) {
        if (!bells.response || i < 0 || i > 3)
            return {};
        if (i != bells.tune[bells.cursor]) {
            bells.cursor = 0;
            bells.response = false;
            bells.mistake = true;
            bells.age = 1;
            bells.nextCue = .58;
            return {i == 3 ? Noise::Rustle : Noise::LowPing, true};
        }
        auto beat = ring(i);
        if (++bells.cursor == bells.count) {
            bells.response = false;
            bells.nextVerse = true;
            bells.cursor = 0;
            bells.nextCue = 1;
            beat.point = board.lane(i);
        }
        return beat;
    }
    if (game == RoomGame::Stars) {
        if (i < 0 || i >= 3 || stars.rest > 0)
            return {};
        stars.started = true;
        if (i != stars.lane) {
            stars.from = stars.basket;
            stars.lane = i;
            stars.slide = 0;
        }
        if (!reduced)
            return {};
        stars.basket = stars.lane;
        return finishFall(board);
    }
    if (!canStep(i))
        return {};
    post.cell += steps[i];
    post.lastMove = i;
    post.wait = reduced ? 0 : .26;
    if (post.cell == map().letter && !post.carrying) {
        post.carrying = true;
        return {Noise::Chime, true, {}, board.stone(post.cell)};
    }
    if (post.cell == map().box && post.carrying) {
        post.pending = true;
        post.wait = reduced ? .48 : .85;
        return {Noise::None, true, board.stone(post.cell)};
    }
    return {Noise::Paw, true};
}

GameBeat RoomChallenge::advance(double dt, GameBoard board, int score, bool reduced, std::mt19937 &rng) {
    if (game == RoomGame::Bells) {
        bells.age += dt;
        if (bells.response || (bells.nextCue -= dt) > 0)
            return {};
        if (std::exchange(bells.nextVerse, false))
            extend(rng);
        bells.mistake = false;
        if (bells.cursor == bells.count) {
            bells.cursor = 0;
            bells.response = true;
            return {};
        }
        bells.nextCue = .82;
        return ring(bells.tune[bells.cursor++]);
    }
    if (game == RoomGame::Stars) {
        stars.slide = std::min(1., stars.slide + dt * 4.9);
        stars.basket =
            reduced ? double(stars.lane) : mix(stars.from, stars.lane, ramp(0, 1, stars.slide));
        if (stars.rest > 0) {
            stars.rest = std::max(0., stars.rest - dt);
            if (stars.rest == 0) {
                stars.lucky = otherLane(stars.lane, rng);
                stars.rain = otherLane(stars.lucky, rng);
                stars.progress = 0;
            }
        } else if (stars.started && !reduced) {
            stars.progress = std::min(1., stars.progress + dt / (2.40 - .145 * score));
            if (stars.progress >= 1)
                return finishFall(board);
        }
        return {};
    }
    post.wait = std::max(0., post.wait - dt);
    if (post.wait <= 0 && post.pending && size_t(score) < post.route.size()) {
        post.level = score;
        post.carrying = post.pending = false;
        post.cell = map().start;
    }
    return {};
}
} // namespace win
