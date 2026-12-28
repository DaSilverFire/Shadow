#pragma once
// Warm daylight and plum at night, with a readable accent from the current pet.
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
    static constexpr Tone soot{.177, .115, .117}, night{.144, .121, .178}, cream{1., .969, .909};

    /// The page, and further down the floor of the room in Play.
    Tone ground() const { return dark ? night : mix({1., .951, .875}, eye, .14); }
    Colour page() const { return with(ground()); }
    Colour room() const { return with(dark ? Tone{.177, .146, .213} : mix(ground(), white, .21)); }
    Tone words() const { return dark ? cream : soot; }
    Colour ink(double a = 1) const { return with(words(), a); }
    /// For what comes second. Still easy to read on every page.
    Colour soft() const { return ink(dark ? .78 : .81); }
    /// The one strong thing on a page: what is chosen, and the first thing to press.
    Tone accent() const { return dark ? eye : soot; }
    Colour strong(double a = 1) const { return with(accent(), a); }
    Colour strongLit() const { return with(dark ? mix(eye, white, .28) : mix(soot, eye, .16)); }
    Colour onStrong() const { return with(dark ? soot : eye); }
    /// Whatever else can be pressed, and the same under the pointer. Switched on, and that under
    /// the pointer. All of it is a little white over the page, or a little ink on a card.
    double field(int i) const {
        static constexpr double card[] = {.067, .115, .139, .20}, late[] = {.093, .156, .19, .263},
                                day[] = {.64, .89, .91, .99};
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
    Colour card() const { return with(dark ? Tone{.211, .180, .246} : mix(cream, white, .24)); }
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
