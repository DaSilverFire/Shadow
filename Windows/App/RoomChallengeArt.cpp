#include "RoomChallenge.hpp"

namespace win {
namespace {
// Use the same illustrations in the scene, shelf and keyboard controls.
// Local art coordinates have the same upward axis as the room floor.
constexpr Colour tint(unsigned rgb, float a = 1) {
    return {float(rgb >> 16) / 255, float((rgb >> 8) & 255) / 255, float(rgb & 255) / 255, a};
}
constexpr auto ink = tint(0x402640), cream = tint(0xfff1d7), glow = tint(0xfffbed);
struct Enamel {
    Ui &ui;
    Spot origin;
    double scale, c, s;
    Enamel(Ui &u, Spot at, double size, double angle = 0)
        : ui(u), origin(at), scale(size), c(std::cos(angle)), s(std::sin(angle)) {}
    Spot at(double x, double y) const {
        return origin + Spot{(x * c - y * s) * scale, -(x * s + y * c) * scale};
    }
    void stroke(vector<Spot> path, Colour colour, double width) const {
        for (auto &p : path)
            p = at(p.x, p.y);
        ui.line(path, colour, width * scale);
    }
    void coat(vector<Spot> path, Colour light, Colour dark, double width = 2.5, bool rim = true) const {
        double low = 1e6, high = -1e6;
        for (auto &p : path) {
            p = at(p.x, p.y);
            low = std::min(low, p.y);
            high = std::max(high, p.y);
        }
        path.push_back(path.front());
        if (rim)
            ui.line(path, cream, (width + 4) * scale);
        light.a *= float(ui.fade);
        dark.a *= float(ui.fade);
        ui.wash(path, low, high, light, dark);
        ui.line(path, ink, width * scale);
    }
    // Rounded corners on the wooden bases, handles, basket rim and letter.
    void plaque(double x, double y, double w, double h, double radius, Colour top, Colour bottom,
                bool rim = true) const {
        vector<Spot> outline;
        outline.reserve(20);
        for (int i = 0; i < 4; ++i) {
            const double left = x + (i == 1 || i == 2 ? radius : w - radius);
            const double base = y + (i < 2 ? h - radius : radius);
            for (int j = 0; j <= 4; ++j) {
                const double a = (i + j * .25) * pi * .5;
                outline.push_back({left + radius * std::cos(a), base + radius * std::sin(a)});
            }
        }
        coat(std::move(outline), top, bottom, 2.3, rim);
    }
    void heart(Colour colour, double y = 0) const {
        vector<Spot> points;
        for (int i = 0; i < 32; ++i) {
            const double a = i * pi / 16, x = std::sin(a);
            points.push_back({10 * x * x * x, y + 1.8 +
                                                  .61 * (13 * std::cos(a) - 5 * std::cos(2 * a) -
                                                         2 * std::cos(3 * a) - std::cos(4 * a))});
        }
        coat(std::move(points), colour, colour, 1.85, false);
    }
    static vector<Spot> star(double radius) {
        vector<Spot> points;
        auto vertex = [&](int i) {
            const double a = i * pi / 5, r = radius * (i % 2 ? .56 : 1);
            return Spot{r * std::sin(a), r * std::cos(a)};
        };
        for (int i = 0; i < 10; ++i) {
            const auto p = vertex(i), a = vertex(i - 1), b = vertex(i + 1);
            const double f = i % 2 ? .17 : .31;
            for (int j = 0; j < 4; ++j) {
                const double t = j / 3., u = f * (1 - t) * (1 - t), v = f * t * t;
                points.push_back(
                    {p.x + u * (a.x - p.x) + v * (b.x - p.x), p.y + u * (a.y - p.y) + v * (b.y - p.y)});
            }
        }
        return points;
    }
    void bell(int i) const {
        constexpr Colour light[] = {tint(0xffb89e), tint(0xa2f2c1), tint(0xe4c4ff)};
        constexpr Colour dark[] = {tint(0xe35359), tint(0x26a296), tint(0x9262de)};
        plaque(-40, -28, 80, 13, 6, tint(0xab6953), tint(0x663844));
        plaque(-4, 18, 8, 15, 3, tint(0xffe8a5), tint(0xc2783c));
        plaque(-11, 27, 22, 10, 5, tint(0xfff5c5), tint(0xfab849));
        vector<Spot> cap;
        for (int j = 0; j <= 28; ++j) {
            const double t = j / 28.;
            cap.push_back({mix(-34, 34, ramp(0, 1, t)), -14 + 147 * t * (1 - t)});
        }
        coat(std::move(cap), light[i], dark[i]);
        plaque(-35, -21, 70, 8, 4, tint(0xfff1ab), tint(0xd68e44), false);
        stroke({{-25, 0}, {-22, 6.5}, {-18, 11}, {-13, 14}}, tint(0xfffdef, .76f), 4.5);
        ui.disc(at(-25, -8), 2 * scale, glow);
        if (i == 0)
            coat(star(12.5), glow, glow, 2, false);
        else if (i == 1)
            heart(glow);
        else
            coat({{-2, 10},
                  {-7, 7},
                  {-10, 2},
                  {-9, -3},
                  {-6, -7},
                  {-1, -9},
                  {4, -8},
                  {8, -5},
                  {10, -1},
                  {4, 0},
                  {0, 2},
                  {-2, 6}},
                 glow, glow, 2, false);
    }
    void fallingStar() const {
        coat(star(36), tint(0xffffad), tint(0xffac23), 2.8);
        auto rim = star(29);
        rim.push_back(rim.front());
        stroke(std::move(rim), tint(0xfff9cd, .88f), 2);
        for (double sign : {-1., 1.}) {
            ui.oval(at(sign * 6, 1), 1.8 * scale, 2.75 * scale, ink);
            ui.oval(at(sign * 10.5, -3.4), 3 * scale, 1.8 * scale, tint(0xee7b51));
        }
        stroke({{-2.6, -2}, {0, -4}, {2.6, -2}}, ink, 1.9);
    }
    void rain() const {
        vector<Spot> path;
        for (int i = 0; i <= 38; ++i) {
            const double a = 2 * pi * i / 38, t = std::sin(a / 2);
            path.push_back({std::sin(a) * (12 + 11 * t), 27 - 53 * t});
        }
        coat(std::move(path), tint(0xdefbff), tint(0x598dda));
        ui.oval(at(-8, -3), 2.7 * scale, 5 * scale, glow);
        ui.disc(at(-6, -12), 1.8 * scale, glow);
    }
    void basket() const {
        coat({{-44, 8},
              {-40, -8},
              {-36, -18},
              {-31, -24},
              {-24, -26},
              {24, -26},
              {31, -24},
              {36, -18},
              {40, -8},
              {44, 8}},
             tint(0xffe694), tint(0xcb7740));
        for (double direction : {-1., 1.}) {
            for (double x = -32; x <= 32; x += 12) {
                const double end = x + direction * 14;
                const double t = std::clamp((36 - direction * x) / 21, 0., 1.);
                stroke({{x, 0}, {mix(x, end, t), -23 * t}}, tint(0x8e4628, .5f), 2.5);
            }
        }
        plaque(-48, 1, 96, 14, 7, tint(0xfff0b9), tint(0xeea94a));
        stroke({{-39, 9}, {4, 9}}, tint(0xffffdb, .8f), 3);
        heart(tint(0xf47b6a), -5);
    }
    void letter() const {
        plaque(-32, -22, 64, 44, 6, tint(0xfff5cf), tint(0xf4c68a));
        stroke({{-29, -18}, {0, 5}, {29, -18}}, tint(0xc78961), 2.4);
        stroke({{-29, 18}, {0, -5}, {29, 18}}, ink, 2.2);
        heart(tint(0xf37773));
    }
    void mailbox() const {
        plaque(-6, -17, 12, 45, 3, tint(0xefbc8d), tint(0xa96342));
        plaque(-32, 3, 64, 43, 12, tint(0xffac91), tint(0xc53550));
        plaque(-31, 4, 39, 42, 12, tint(0xffd4ac), tint(0xf06361), false);
        stroke({{-22, 29}, {-1, 29}}, ink, 6);
        stroke({{-18, 16}, {-5, 16}}, cream, 7);
        stroke({{19, 21}, {19, 57}}, ink, 7);
        stroke({{19, 21}, {19, 57}}, tint(0xedae45), 4);
        plaque(16, 46, 20, 12, 2, tint(0xfff8a9), tint(0xeaa744), false);
        ui.disc(at(19, 22), 3.5 * scale, glow);
    }
    void flowers() const {
        constexpr Colour petals[] = {tint(0xfff4d3), tint(0xffadc4), tint(0xffe597)};
        constexpr Spot centers[] = {{-20, 5}, {18, 4}, {0, 17}};
        for (const auto &v : centers) {
            const auto p = at(v.x, v.y);
            ui.oval(p, 24 * scale, 19 * scale, ink);
            ui.oval(p, 22 * scale, 17 * scale, tint(0x459660));
            ui.oval(at(v.x - 4, v.y + 5), 15 * scale, 10 * scale, tint(0x96d36c));
        }
        for (int i = 0; i < 3; ++i) {
            const auto v = centers[i];
            for (int j = 0; j < 5; ++j) {
                const double a = 2 * pi * j / 5;
                ui.disc(at(v.x + 6 * std::cos(a), v.y + 6 * std::sin(a)), 5 * scale, petals[i]);
            }
            ui.disc(at(v.x, v.y), 4 * scale, tint(0xee8f3d));
        }
    }
};

void stone(Ui &ui, Spot p, double scale, bool option, bool current) {
    const Box slab = Box::around(p, 96 * scale, 62 * scale);
    const double radius = 18 * scale;
    ui.fill(slab.in(-3 * scale), cream, radius + 3 * scale);
    ui.fill(slab, tint(0x915e53), radius);
    ui.edge(slab, ink, 2 * scale, radius);
    const Box top{slab.x, slab.y, slab.w, 56 * scale};
    ui.fill(top, current ? tint(0xffedb0) : tint(0xffdbad), radius);
    ui.edge(top, ink, 2 * scale, radius);
    ui.edge(top.in(7 * scale), tint(0xfffae4, .78f), 2 * scale, 13 * scale);
    for (double x : {-29., -19., -11.})
        ui.oval(p + Spot{x * scale, (10 - 3 * std::cos(x)) * scale}, 2 * scale, 1.4 * scale,
                tint(0xa97253, .45f));
    if (option) {
        ui.edge(top, tint(0x284b46), 7 * scale, radius);
        ui.edge(top.in(1.5 * scale), tint(0x6af0cc), 4 * scale, radius - 1.5 * scale);
    }
}
} // namespace

void RoomChallenge::icon(Ui &ui, RoomGame game, Spot at, double width, int bell) {
    if (game == RoomGame::Bells)
        Enamel(ui, at, width / 86).bell(bell);
    else if (game == RoomGame::Stars)
        Enamel(ui, at, width / 69).fallingStar();
    else if (game == RoomGame::Post)
        Enamel(ui, at, width / 72).letter();
}

void RoomChallenge::below(Ui &ui, const Floor &floor) const {
    const GameBoard board{floor.w, floor.h};
    if (game != RoomGame::Post) {
        const auto &shadow = ToyArt::get(ui)[ToyArt::Shade];
        const double scale = board.scale();
        for (int i = 0; i < 3; ++i)
            ui.place(shadow, floor.page(board.lane(i) - Spot{0, 23 * scale}), 1.3 * scale);
        return;
    }
    const double scale = board.gardenScale();
    for (int i = 0; i < 15; ++i) {
        bool option = false;
        for (int d = 0; d < 4; ++d)
            if (canStep(d) && post.cell + steps[d] == i)
                option = true;
        stone(ui, floor.page(board.stone(i)), scale, option, post.cell == i);
    }
    for (int i = 0; i < 15; ++i)
        if (flower(i))
            Enamel(ui, floor.page(board.stone(i)), scale * .93).flowers();
    Enamel(ui, floor.page(board.stone(map().box)), scale * .87).mailbox();
}

void RoomChallenge::above(Ui &ui, const Floor &floor, double clock, bool reduced) const {
    const GameBoard board{floor.w, floor.h};
    const auto &spark = ToyArt::get(ui)[ToyArt::Spark];
    const double scale = board.scale();
    if (game == RoomGame::Bells) {
        for (int i = 0; i < 3; ++i) {
            const auto p = board.lane(i);
            const bool active = bells.lit() == i;
            const double pulse = reduced || !active ? 0 : std::sin(pi * bells.age / .42);
            if (active) {
                for (double sign : {-1., 1.}) {
                    const Spot q = p + Spot{sign * (38 + 7 * pulse) * scale, (35 + 11 * pulse) * scale};
                    ui.place(spark, floor.page(q), scale * (1.1 + pulse * .35), 1, sign * pulse * .3);
                }
            }
            Enamel(ui, floor.page(p), scale * (1 + .12 * pulse), .15 * std::sin(30 * bells.age) * pulse)
                .bell(i);
        }
    } else if (game == RoomGame::Stars) {
        const double y = board.lane(1).y;
        const double t = reduced ? 0 : stars.progress;
        const double height = (board.ceiling() - 21 * scale - y) * (1 - t * (.68 + .32 * t));
        if (stars.rest <= 0 || (stars.missed && !reduced)) {
            const Spot star{board.lane(stars.lucky).x, y + height};
            const Spot rain{board.lane(stars.rain).x, y + height};
            const double swing = reduced || !stars.started ? 0 : .17 * std::sin(clock * 5);
            Enamel(ui, floor.page(rain), .83 * scale, -swing).rain();
            Enamel(ui, floor.page(star), .96 * scale, swing).fallingStar();
            for (int i = 0; i < 3; ++i) {
                const auto q = star + Spot{(i == 1 ? -15 : 17) * scale, (24 + 16 * i) * scale};
                const double alpha = std::clamp((board.ceiling() - q.y) / 18, 0., 1.);
                if (alpha > 0)
                    ui.place(spark, floor.page(q), (.9 - .22 * i) * scale, 1, 0, alpha);
            }
        }
        const double bounce = reduced || stars.rest <= 0 ? 0 : std::sin(pi * stars.rest / .55) * .1;
        Enamel(ui, floor.page(board.lane(stars.basket)), scale * (1 + bounce)).basket();
    } else {
        const double garden = board.gardenScale();
        const double bounce = reduced ? 0 : 3.8 * std::sin(clock * 3.6);
        const auto letter = board.stone(post.carrying ? post.cell : map().letter);
        const auto offset =
            post.carrying ? Spot{24 * garden, -10 * garden} : Spot{0, (7 + bounce) * garden};
        Enamel(ui, floor.page(letter + offset), garden * (post.carrying ? .54 : 1),
               post.carrying ? -.18 : .12)
            .letter();
        const auto aim = board.stone(goal()) + Spot{-24 * garden, (41 + bounce) * garden};
        ui.place(spark, floor.page(aim), garden * .84);
    }
}
} // namespace win
