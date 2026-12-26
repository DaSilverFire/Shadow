#pragma once
// Bright Eyes. By day a page has the colour of the cat's eyes. By night it is dark for all of
// them, and only the eyes shine. The same colours and rules as in Look.swift.
#include "Base.hpp"

namespace win {
struct Tone {
    double r = 0, g = 0, b = 0;
    bool operator==(const Tone &o) const { return r == o.r && g == o.g && b == o.b; }
};
inline Tone mix(Tone a, Tone b, double f) { return {mix(a.r, b.r, f), mix(a.g, b.g, f), mix(a.b, b.b, f)}; }
inline Colour with(Tone t, double opacity = 1) { return {float(t.r), float(t.g), float(t.b), float(opacity)}; }
inline Colour mix(Colour a, Colour b, double f) {
    return {float(mix(double(a.r), b.r, f)), float(mix(double(a.g), b.g, f)), float(mix(double(a.b), b.b, f)), float(mix(double(a.a), b.a, f))};
}
constexpr Tone white{1, 1, 1};

struct Look {
    Tone eye{1, .8235, .3412};
    bool dark = false;
    /// On a card, which is so bright by day that a little more white would not be seen.
    bool raised = false;

    /// Nearly black, for words by day, and for words on the colour of the eyes by night.
    static constexpr Tone soot{.114, .090, .063}, night{.129, .122, .157}, cream{.984, .969, .941};

    /// The page, and further down the floor of the room in Play.
    Tone ground() const { return dark ? night : eye; }
    Colour page() const { return with(ground()); }
    Colour room() const { return with(dark ? Tone{.176, .165, .208} : mix(eye, white, .52)); }
    Tone words() const { return dark ? cream : soot; }
    Colour ink(double a = 1) const { return with(words(), a); }
    /// For what comes second. Still easy to read on every page.
    Colour soft() const { return ink(dark ? .76 : .80); }
    /// The one strong thing on a page: what is chosen, and the first thing to press.
    Tone accent() const { return dark ? eye : soot; }
    Colour strong(double a = 1) const { return with(accent(), a); }
    Colour strongLit() const { return with(dark ? mix(eye, white, .28) : mix(soot, eye, .16)); }
    Colour onStrong() const { return with(dark ? soot : eye); }
    /// Whatever else can be pressed, and the same under the pointer. Switched on, and that under
    /// the pointer. All of it is a little white over the page, or a little ink on a card.
    double field(int i) const {
        static constexpr double card[] = {.07, .13, .15, .21}, late[] = {.10, .19, .21, .29}, day[] = {.36, .62, .80, .96};
        return (raised ? card : dark ? late : day)[i];
    }
    Colour tint(int i) const { return with(raised ? words() : white, field(i)); }
    Colour pale() const { return tint(0); }
    Colour paleLit() const { return tint(1); }
    Colour full() const { return tint(2); }
    Colour fullLit() const { return tint(3); }
    Colour groove() const { return ink(dark ? .22 : .20); }
    /// Behind the cat on the first page. By night it is a full moon.
    Colour moon() const { return dark ? with(eye) : with(white, .32); }
    /// Lies over a page, so nothing may shine through.
    Colour card() const { return with(dark ? Tone{.204, .192, .239} : mix(eye, white, .86)); }
    /// The same cat with the light switched on or off, and on a card.
    Look switched() const { return {eye, !dark, raised}; }
    Look onCard() const { return {eye, dark, true}; }

    /// How bright it is to the eye, from 0 to 1. As in WCAG.
    static double light(Tone c) {
        const auto f = [](double v) { return v <= .03928 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
        return .2126 * f(c.r) + .7152 * f(c.g) + .0722 * f(c.b);
    }
    /// Eyes can have any colour, and a page has to be read. A dark one gets lighter until it can.
    static Tone readable(Tone c) {
        c = {std::clamp(c.r, 0., 1.), std::clamp(c.g, 0., 1.), std::clamp(c.b, 0., 1.)};
        while (light(c) < .40)
            c = mix(c, white, .04);
        return c;
    }
};
} // namespace win
