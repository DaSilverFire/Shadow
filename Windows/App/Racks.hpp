#pragma once
// Everything there is to put on, in the order of the Mac app, with its names and its colours.
// Made by script/wardrobe.py from what the Mac app has, for both to have the same. Change it there.
#include "Base.hpp"

namespace win {
enum class Hat : uint32_t {
    none, beanie, cap, crown, top, sprout, beret, wizard, mushroom, daisy, frog, chef, cowboy, party, propeller, pirate, berry, sailor, duck, hearts,
    halo, saucer, night, ribbon, santa, deer, elf, frost, cookie, pine, teacup, post, vinyl, tulip, planet, trail, orange, fireworks, sparkler
};
enum class Clothes : uint32_t {
    none, knit, varsity, overalls, sailor, rain, tux, bee, stars, argyle, explorer, check, claus, nordic, elf, snow, icing, tinsel, cafe, courier,
    spectrum, meadow, comet, quilt, gala
};
enum class Eyewear : uint32_t {
    none, round, shades, love, scholar, flower, aviator, star, cat, monocle, arcade, goggles, rudolf, candy, holly, ice, lights, snowball, sugar,
    wings, remix, vine, astral, peak, year
};
enum class Back : uint32_t {
    none, pack, angel, butterfly, bat, windup, ladybug, dino, rocket, bear, bee, gift, sack, sleigh, snow, canes, wreath, stocking, teapot, mail,
    stereo, bouquet, scope, bedroll, confetti, firework
};
enum class Wear : uint32_t { none, collar, bandana, bow, scarf };
enum class Pattern : uint32_t { plain, edge, dots, plaid, chevron };
enum class Charm : uint32_t { disc, heart, star, none, bell, clock };
enum class ChristmasLook { santa, deer, elf, snow, ginger, tree };
namespace racks {
struct Piece {
    const wchar_t *name;
    uint32_t dye; // before anybody has chosen another colour
};
constexpr Piece hats[] = {
    {L"None", 0}, {L"Beanie", 0xd84255}, {L"Cap", 0x347ccc}, {L"Crown", 0xffbd34}, {L"Top hat", 0x38345a}, {L"Sprout", 0x5cba47}, {L"Beret", 0xcd344e},
    {L"Wizard", 0x6741be}, {L"Mushroom", 0xf03839}, {L"Daisy", 0xfff4dd}, {L"Frog", 0x75c84f}, {L"Chef", 0xfff7e4}, {L"Cowboy", 0xc27b3f},
    {L"Party", 0x25baca}, {L"Propeller", 0xffb025}, {L"Pirate", 0x363252}, {L"Strawberry", 0xf64363}, {L"Sailor cap", 0xf4f3e2},
    {L"Duckling", 0xffd03f}, {L"Hearts", 0xff406a}, {L"Halo", 0xffd33e}, {L"UFO", 0x709bdb}, {L"Nightcap", 0x796bd5}, {L"Ribbon", 0xf5417c},
    {L"Santa hat", 0xe12939}, {L"Antlers", 0x995832}, {L"Elf hat", 0x169565}, {L"Snow hat", 0x333353}, {L"Cookie", 0xcf7639}, {L"Fir tree", 0x139258},
    {L"Teacup", 0x4cbaba}, {L"Post cap", 0x3860a9}, {L"Vinyl", 0xef4778}, {L"Tulip", 0xf45565}, {L"Planet", 0x8961db}, {L"Trail hat", 0xb97446},
    {L"Orange", 0xff901e}, {L"Fireworks crown", 0xffbc35}, {L"Sparkler band", 0x5663db}
};
constexpr Piece clothes[] = {
    {L"None", 0}, {L"Sweater", 0xd44451}, {L"Varsity", 0x328568}, {L"Overalls", 0x346bb5}, {L"Sailor", 0x284e94}, {L"Raincoat", 0xffbd29},
    {L"Tuxedo", 0x353046}, {L"Bumblebee", 0xffb824}, {L"Pajamas", 0x8672d5}, {L"Argyle", 0x569179}, {L"Explorer", 0xb48a4e}, {L"Gingham", 0xe9495e},
    {L"Santa coat", 0xd8203a}, {L"Snowflakes", 0xb4213b}, {L"Elf tunic", 0x178151}, {L"Snow coat", 0xebf7ff}, {L"Icing", 0xbd692e},
    {L"Tinsel", 0x097048}, {L"Cafe apron", 0x269493}, {L"Courier", 0x3e68b4}, {L"Equalizer", 0x363056}, {L"Meadow", 0x15826c}, {L"Comet", 0x5840a6},
    {L"Puffer", 0xe76733}, {L"Golden tux", 0xffb838}
};
constexpr Piece glasses[] = {
    {L"None", 0}, {L"Round", 0xffbd42}, {L"Shades", 0x433c69}, {L"Heart eyes", 0xff4678}, {L"Bookworm", 0xa76640}, {L"Daisies", 0xfff5c7},
    {L"Pilot", 0xf19a37}, {L"Superstar", 0xffca23}, {L"Cat eye", 0x2ebbbb}, {L"Monocle", 0xffbd42}, {L"Arcade", 0x282843}, {L"Goggles", 0xfb612c},
    {L"Red nose", 0xf22232}, {L"Peppermint", 0xf1243e}, {L"Holly", 0x0c7d4c}, {L"Frost", 0x81dffb}, {L"Lights", 0x29604c}, {L"Snowballs", 0x6495d3},
    {L"Sugar rings", 0xc26d43}, {L"Wing tips", 0x2853a2}, {L"Remix", 0xff3978}, {L"Vines", 0x317350}, {L"Starlight", 0x7b54cb}, {L"Alpine", 0x264957},
    {L"2027", 0xffc336}
};
constexpr Piece backs[] = {
    {L"None", 0}, {L"Backpack", 0xe34143}, {L"Angel", 0xfff5de}, {L"Butterfly", 0xdb68cd}, {L"Bat wings", 0x554488}, {L"Wind-up", 0xffb52a},
    {L"Ladybug", 0xf04348}, {L"Dinosaur", 0x359870}, {L"Jetpack", 0x5699f1}, {L"Teddy", 0xcf884c}, {L"Bee wings", 0x94def3}, {L"Present", 0xe43d50},
    {L"Toy sack", 0xb81632}, {L"Sleigh", 0xc33236}, {L"Snow pal", 0xecfaff}, {L"Candy canes", 0xe62b3c}, {L"Wreath", 0x159659},
    {L"Stocking", 0xe63040}, {L"Teapot", 0x55babb}, {L"Mailbag", 0xbb633a}, {L"Stereo", 0x4969d7}, {L"Bouquet", 0xffaa56}, {L"Telescope", 0x6352be},
    {L"Bedroll", 0x35795a}, {L"Confetti cape", 0x753bc7}, {L"Firework", 0xf04460}
};
constexpr const wchar_t *wears[] = {L"None", L"Collar", L"Bandana", L"Bow", L"Scarf"};
constexpr const wchar_t *patterns[] = {L"Solid", L"Trim", L"Dots", L"Plaid", L"Zigzag"};
constexpr const wchar_t *charms[] = {L"Disc", L"Heart", L"Star", L"None", L"Bell", L"Midnight"};
constexpr const wchar_t *christmas[] = {L"Santa", L"Reindeer", L"Elf", L"Snowman", L"Gingerbread", L"Christmas tree"};
} // namespace racks
/// What a piece of all that is dyed with. The shader knows them by their numbers.
enum class Ink {
    fabric, gold, hat, brim, milk, red, cloth, hem, highlight, dark, leaf, wheat, rose, sky, lilac, orange, frame, hinge, shine, lens, bag, seam, light, navy, cocoa, white
};
} // namespace win
