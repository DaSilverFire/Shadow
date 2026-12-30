#pragma once
// What a pet can be given of one's own: colours for his coat, his eyes and his toe beans, something
// to wear around his neck, on his head, before his eyes and on his back, clothes, and another shape
// for his ears, his face, his tail and his markings. Colours are 0xRRGGBB. Whatever isn't chosen stays the way he was made. The
// counterpart of PetFinish and PetWardrobe.swift.
#include "Racks.hpp"
#include "Memes.hpp"
#include "BodyDetails.hpp"
#include <optional>

namespace win {
/// Read the shared catalogue once. The stable key identifies a design across releases.
struct PetDesign {
    int index;
    wstring key, title, base;
    SCLookInfo info;
    bool classic() const { return index <= 16; }
    static const vector<PetDesign> &all();
    static const PetDesign *find(const wstring &key);
};
struct Finish {
    enum Ears : uint32_t { OwnEars, Short, Tall, Tilted };
    enum Tail : uint32_t { OwnTail, Slim, Plume, Brush };
    enum Face : uint32_t { OwnFace, Round, Narrow };
    enum Marks : uint32_t { OwnMarks, Socks, Blaze, Spots };
    enum Glint : uint32_t { Natural, Shine, Star, Heart };
    enum TailInk : uint32_t { Unpainted, Tip, Rings, Fade };
    using Dye = std::optional<uint32_t>;
    static constexpr uint32_t red = 0xe84850;

    wstring lookKey;
    const PetDesign *design(const wstring &base) const {
        const auto *d = PetDesign::find(lookKey);
        return d && d->base == base ? d : nullptr;
    }
    void selectLook(const PetDesign *);
    Dye coat, eyes, otherEye, beans;
    FurColors regions;
    BodyShape proportions;
    GroomStyle groom;
    CreatorRef creator;
    Wear wear = Wear::none;
    Pattern pattern = Pattern::edge;
    Charm charm = Charm::disc;
    uint32_t fabric = red;
    Hat hat = Hat::none;
    Clothes clothes = Clothes::none;
    Eyewear glasses = Eyewear::none;
    Back back = Back::none;
    Dye hatDye, clothDye, glassDye, backDye; // or the colour it comes in
    Ears ears = OwnEars;
    Tail tail = OwnTail;
    Face face = OwnFace;
    Marks marks = OwnMarks;
    Dye markDye;
    Glint glint = Natural;
    TailInk tip = Unpainted;
    Dye glintColor, tipColor;

    // Whole v1 outfits keep their original appearance and key. Editing any
    // piece expands the selection, leaving the regular wardrobe underneath.
    int meme = 0;
    SetSelection pieces{};
    bool ownMemeCoat = false, regularReaction = false;
    bool hasSet() const { return meme || pieces != SetSelection{}; }
    SetSelection wearing() const { return meme ? selection(sc_set_all(meme)) : pieces; }
    bool validSet(SCSpecies family) const {
        return meme ? pieces == SetSelection{} && costume(meme, family) : sc_set_valid(parts(pieces), family);
    }
    int setAction() const { return meme || pieces == SetSelection{} ? meme : sc_set_complete(parts(pieces)); }
    bool alienCoat() const {
        const int set = setAction();
        return !ownMemeCoat && (set == SCFlourishGnarp || set == SCFlourishGeeble);
    }
    // Called on the effective appearance after a complete set has been fitted.
    BodyFit bodyFit(const wstring &base) const {
        const auto *look = design(base);
        const bool alien = alienCoat();
        auto style = groom;
        if (alien)
            style.pattern = 0;
        return {look ? look->index : 0, coat ? int(*coat & 0xffffff) : -1,
                alien ? FurColors{} : regions, proportions, alien, style, creator->face, creator->detail.fit()};
    }
    bool coversMount(int mount) const;
    bool coversHair() const {
        return coversMount(SCWearHat) ||
               std::any_of(creator->parts.begin(), creator->parts.end(), [](const auto &piece) {
                   return piece.mount == SCWearHat && piece.shape == SCWearBase;
               });
    }
    // Call only after a user-confirmed replacement. Other slots remain intact.
    void uncoverMount(int mount);
    const Costume *silhouette() const {
        const auto set = wearing();
        for (int slot : {SCSetHead, SCSetDetail, SCSetBack})
            if (set[slot])
                return costume(set[slot]);
        return nullptr;
    }
    void wearMeme(const Costume *style) {
        meme = style ? style->kind : 0;
        pieces = {};
        if (!style)
            ownMemeCoat = regularReaction = false;
    }
    bool equip(int slot, const Costume *style) {
        if (slot < SCSetHead || slot > SCSetNeck || (style && !sc_set_piece_name(style->kind, slot)))
            return false;
        auto next = wearing();
        if (style && !sc_set_valid(parts(next), style->family))
            return false;
        next[slot] = style ? style->kind : 0;
        if (next == SetSelection{})
            wearMeme(nullptr);
        else
            meme = 0, pieces = next;
        return true;
    }
    Finish appearance(SCSpecies family) const {
        Finish f = *this;
        if (!hasSet() || !validSet(family)) {
            f.wearMeme(nullptr);
            return f;
        }
        if (!meme) {
            if (pieces[SCSetHead] || pieces[SCSetDetail])
                f.hat = Hat::none;
            if (pieces[SCSetHead] == SCFlourishToast)
                f.glasses = Eyewear::none;
            if (pieces[SCSetBack])
                f.back = Back::none;
            if (const auto *jacket = costume(pieces[SCSetClothes])) {
                const auto layer = Finish{}.paint(*jacket);
                f.clothes = layer.clothes;
                f.clothDye = layer.clothDye;
            }
            if (const auto *neck = costume(pieces[SCSetNeck])) {
                const auto layer = Finish{}.paint(*neck);
                f.wear = layer.wear;
                f.charm = layer.charm;
                f.pattern = layer.pattern;
                f.fabric = layer.fabric;
            }
            if (const auto *complete = costume(setAction()))
                f.palette(*complete);
            return f;
        }
        return paint(*costume(meme));
    }

  private:
    Finish paint(const Costume &style) const {
        Finish f = *this;
        const int kind = style.kind;
        f.hat = Hat::none;
        f.glasses = Eyewear::none;
        if (kind == SCFlourishGeeble || kind == SCFlourishSnoop || kind == SCFlourishBanana)
            f.back = Back::none;
        switch (kind) {
        case SCFlourishGnarp:
            f.clothes = Clothes::stars; f.clothDye = 0x6347cc; f.wear = Wear::none; break;
        case SCFlourishGeeble:
            f.wear = Wear::collar; f.fabric = 0x7240bf; f.charm = Charm::star; break;
        case SCFlourishKeys:
            f.clothes = Clothes::knit; f.clothDye = 0x38bddf; break;
        case SCFlourishBanana:
            f.clothes = Clothes::rain; f.clothDye = 0xffce29; f.wear = Wear::none; break;
        case SCFlourishToast:
            f.wear = Wear::none; break;
        case SCFlourishWow:
            f.wear = Wear::bandana; f.fabric = 0x287a95; f.pattern = Pattern::dots; break;
        case SCFlourishFetch:
            f.clothes = Clothes::varsity; f.clothDye = 0x275fc8; f.wear = Wear::none; break;
        case SCFlourishSnoop:
            f.wear = Wear::bandana; f.pattern = Pattern::edge; f.fabric = 0xe13531; break;
        case SCFlourishBongo:
            f.clothes = Clothes::varsity; f.clothDye = 0x1a9994; f.wear = Wear::none; break;
        case SCFlourishHuh:
            f.wear = Wear::bow; f.fabric = 0x6a53cc; break;
        case SCFlourishSip:
            f.clothes = Clothes::argyle; f.clothDye = 0x307d79; f.wear = Wear::none; break;
        case SCFlourishBonk:
            f.wear = Wear::bandana; f.pattern = Pattern::chevron; f.fabric = 0xe74430; break;
        case SCFlourishSong:
            f.clothes = Clothes::tux; f.clothDye = 0x513aa3; f.wear = Wear::bow; f.fabric = 0xff6877; break;
        case SCFlourishDive:
            f.clothes = Clothes::nordic; f.clothDye = 0xc83342; f.wear = Wear::scarf; f.fabric = 0x61d4ef; break;
        case SCFlourishPhone:
            f.clothes = Clothes::explorer; f.clothDye = 0x4f598d; f.back = Back::none; f.wear = Wear::none; break;
        case SCFlourishLeaves:
            f.wear = Wear::scarf; f.pattern = Pattern::plaid; f.fabric = 0x2d9770; break;
        case SCFlourishStack:
            f.clothes = Clothes::check; f.clothDye = 0xbe3a34; f.wear = Wear::none; break;
        case SCFlourishCarrot:
            f.clothes = Clothes::overalls; f.clothDye = 0x508e60; f.wear = Wear::none; break;
        case SCFlourishMagic:
            f.clothes = Clothes::tux; f.clothDye = 0x282040; f.wear = Wear::bow; f.fabric = 0xf55380; break;
        case SCFlourishBamboo:
            f.clothes = Clothes::overalls; f.clothDye = 0x357953; f.wear = Wear::none; break;
        case SCFlourishBee:
            f.clothes = Clothes::bee; f.clothDye = 0xffb729; f.wear = Wear::none; break;
        case SCFlourishSushi:
            f.clothes = Clothes::check; f.clothDye = 0xd34a37; f.wear = Wear::none; break;
        case SCFlourishLantern:
            f.clothes = Clothes::stars; f.clothDye = 0x374d87; f.wear = Wear::none; break;
        case SCFlourishBin:
            f.clothes = Clothes::rain; f.clothDye = 0x2c887d; f.wear = Wear::none; break;
        case SCFlourishCookie:
            f.clothes = Clothes::knit; f.clothDye = 0x293953; f.wear = Wear::none; break;
        case SCFlourishSplash:
            f.clothes = Clothes::sailor; f.clothDye = 0x3e93cb; f.wear = Wear::none; break;
        case SCFlourishSleuth:
            f.clothes = Clothes::explorer; f.clothDye = 0x9a643e; f.wear = Wear::none; break;
        case SCFlourishCheer:
            f.clothes = Clothes::varsity; f.clothDye = 0xc41e48; f.wear = Wear::none; break;
        case SCFlourishSolo:
            f.clothes = Clothes::spectrum; f.clothDye = 0x302257; f.wear = Wear::none; break;
        case SCFlourishDiver:
            f.clothes = Clothes::sailor; f.clothDye = 0x1a7594; f.wear = Wear::none; break;
        case SCFlourishSpa:
            f.clothes = Clothes::knit; f.clothDye = 0x85e1cc; f.wear = Wear::none; break;
        case SCFlourishDisco:
            f.clothes = Clothes::comet; f.clothDye = 0x483898; f.wear = Wear::none; break;
        case SCFlourishTwist:
            f.clothes = Clothes::none; f.wear = Wear::bandana; f.pattern = Pattern::plaid; f.fabric = 0xd33938; break;
        case SCFlourishScholar:
            f.clothes = Clothes::varsity; f.clothDye = 0x29395b; f.wear = Wear::bow; f.fabric = 0xe9a130; f.pattern = Pattern::plain; break;
        case SCFlourishRanger:
            f.clothes = Clothes::explorer; f.clothDye = 0x699246; f.wear = Wear::bandana; f.fabric = 0xe05531; f.pattern = Pattern::edge; break;
        case SCFlourishEmber:
            f.clothes = Clothes::knit; f.clothDye = 0xb5492c; f.wear = Wear::scarf; f.fabric = 0x39747c; f.pattern = Pattern::plaid; break;
        case SCFlourishDaisy:
            f.clothes = Clothes::meadow; f.clothDye = 0x5eb5a6; f.wear = Wear::none; break;
        case SCFlourishWire:
            f.clothes = Clothes::tux; f.clothDye = 0xbe3044; f.wear = Wear::bow; f.fabric = 0xf3b527; f.pattern = Pattern::plain; break;
        case SCFlourishTrick:
            f.clothes = Clothes::tux; f.clothDye = 0x543675; f.wear = Wear::bow; f.fabric = 0xdb2364; f.pattern = Pattern::plain; break;
        case SCFlourishFloat:
            f.clothes = Clothes::sailor; f.clothDye = 0x1e537f; f.wear = Wear::none; break;
        case SCFlourishTropics:
            f.clothes = Clothes::meadow; f.clothDye = 0x319a85; f.wear = Wear::none; break;
        case SCFlourishForage:
            f.clothes = Clothes::overalls; f.clothDye = 0x407459; f.wear = Wear::bandana; f.fabric = 0xaa3a39; f.pattern = Pattern::edge; break;
        case SCFlourishRelay:
            f.clothes = Clothes::varsity; f.clothDye = 0xc53e30; f.wear = Wear::none; f.back = Back::none; break;
        case SCFlourishMarshal:
            f.clothes = Clothes::explorer; f.clothDye = 0xa96135; f.wear = Wear::bandana; f.fabric = 0xce3843; f.pattern = Pattern::edge; break;
        case SCFlourishRose:
            f.clothes = Clothes::meadow; f.clothDye = 0xc13b65; f.wear = Wear::none; break;
        case SCFlourishPicnic:
            f.clothes = Clothes::cafe; f.clothDye = 0x26785a; f.wear = Wear::none; f.back = Back::none; break;
        case SCFlourishDash:
            f.clothes = Clothes::varsity; f.clothDye = 0x139598; f.wear = Wear::none; break;
        case SCFlourishCinema:
            f.clothes = Clothes::sailor; f.clothDye = 0xd63c3a; f.wear = Wear::none; break;
        case SCFlourishParade:
            f.clothes = Clothes::varsity; f.clothDye = 0x264b85; f.wear = Wear::bow; f.fabric = 0xffc549; f.pattern = Pattern::plain; break;
        case SCFlourishMidnight:
            f.clothes = Clothes::stars; f.clothDye = 0x332865; f.wear = Wear::scarf; f.fabric = 0x3670a2; f.pattern = Pattern::plaid; break;
        case SCFlourishWayfinder:
            f.clothes = Clothes::quilt; f.clothDye = 0x2e7367; f.wear = Wear::none; f.back = Back::none; break;
        case SCFlourishBeekeeper:
            f.clothes = Clothes::bee; f.clothDye = 0xf5bc3e; f.wear = Wear::none; break;
        case SCFlourishSnug:
            f.clothes = Clothes::nordic; f.clothDye = 0xb54145; f.wear = Wear::scarf; f.fabric = 0x1b7868; f.pattern = Pattern::plaid; break;
        case SCFlourishMoon:
            f.clothes = Clothes::stars; f.clothDye = 0x4f5ca6; f.wear = Wear::none; break;
        }
        f.palette(style);
        return f;
    }
    void palette(const Costume &style) {
        if (!ownMemeCoat) {
            coat = style.coat ? Dye(style.coat) : std::nullopt;
            if (style.high()) {
                eyes = otherEye = style.family == SCSpeciesDog ? 0xffc544u : 0x7deeffu;
                glint = Star;
                glintColor = 0xfffbd8;
            }
        }
    }

  public:
    bool operator==(const Finish &) const = default;
    /// Nothing of all this can be seen.
    bool plain() const {
        return !hasSet() && lookKey.empty() && !coat && !eyes && !otherEye && !beans && wear == Wear::none && hat == Hat::none && clothes == Clothes::none && glasses == Eyewear::none &&
               back == Back::none && ears == OwnEars && tail == OwnTail && face == OwnFace && marks == OwnMarks &&
               glint == Natural && tip == Unpainted && regions.empty() && proportions.empty() &&
               groom.empty() && !creator;
    }
    /// He reaches higher than others.
    bool tall() const { return meme || pieces[SCSetHead] || pieces[SCSetDetail] || hat != Hat::none || ears == Tall ||
                               (creator && (creator->has(SCWearHat) || creator->detail.hair || creator->detail.earTufts ||
                                            creator->detail.lengthL > 0 || creator->detail.lengthR > 0)); }
    /// The colours of what he has on, which come along with it as long as nobody has chosen others.
    uint32_t hatColour() const { return hatDye.value_or(racks::hats[size_t(hat)].dye); }
    uint32_t clothColour() const { return clothDye.value_or(racks::clothes[size_t(clothes)].dye); }
    uint32_t glassColour() const { return glassDye.value_or(racks::glasses[size_t(glasses)].dye); }
    uint32_t backColour() const { return backDye.value_or(racks::backs[size_t(back)].dye); }
    static constexpr uint32_t cream = 0xffefcf; // of markings
    static Finish christmas(ChristmasLook);
    /// The same one in these clothes. His colours, ears and markings stay as they are.
    Finish in(const Finish &outfit) const {
        Finish f = *this;
        f.meme = outfit.meme;
        f.pieces = outfit.pieces;
        f.ownMemeCoat = outfit.ownMemeCoat;
        f.regularReaction = outfit.regularReaction;
        f.wear = outfit.wear, f.pattern = outfit.pattern, f.charm = outfit.charm, f.fabric = outfit.fabric;
        f.hat = outfit.hat, f.clothes = outfit.clothes, f.glasses = outfit.glasses, f.back = outfit.back;
        f.hatDye = outfit.hatDye, f.clothDye = outfit.clothDye, f.glassDye = outfit.glassDye, f.backDye = outfit.backDye;
        return f;
    }
    static std::array<float, 3> rgb(uint32_t v) { return {float(v >> 16 & 255) / 255, float(v >> 8 & 255) / 255, float(v & 255) / 255}; }
};

// A set is a shortcut to four existing slots. Its parts and dyes use the
// same stored names as any other outfit, and can be changed independently.
struct OutfitSet {
    const wchar_t *name;
    Hat hat;
    Clothes clothes;
    Eyewear glasses;
    Back back;

    Finish outfit() const {
        Finish f;
        f.hat = hat;
        f.clothes = clothes;
        f.glasses = glasses;
        f.back = back;
        return f;
    }
};
inline constexpr OutfitSet freshSets[] = {
    {L"Tea time", Hat::teacup, Clothes::cafe, Eyewear::sugar, Back::teapot},
    {L"Air mail", Hat::post, Clothes::courier, Eyewear::wings, Back::mail},
    {L"Record shop", Hat::vinyl, Clothes::spectrum, Eyewear::remix, Back::stereo},
    {L"In bloom", Hat::tulip, Clothes::meadow, Eyewear::vine, Back::bouquet},
    {L"Stargazer", Hat::planet, Clothes::comet, Eyewear::astral, Back::scope},
    {L"Trail guide", Hat::trail, Clothes::quilt, Eyewear::peak, Back::bedroll},
};

/// Whatever doesn't lie flat on him: a bow, a tag, a hat, glasses, a backpack, the hood of a coat. Each
/// piece sits on one of his bones, so it needs no movements of its own.
struct Trim {
    vector<SCVertex> vertices;
    vector<uint32_t> indices;
    /// Cut to this one, as each has a chest of another depth, a head of another height and eyes in
    /// another place. Empty if there is none.
    static Trim make(const Finish &, const SCMesh &, const wstring &who, bool canine);
    /// For these he needs another one.
    static bool same(const Finish &a, const Finish &b) {
        return a.wear == b.wear && a.charm == b.charm && a.hat == b.hat && a.clothes == b.clothes && a.glasses == b.glasses && a.back == b.back;
    }

    struct Point {
        float x, y, z;
        constexpr Point(float x, float y, float z) : x(x), y(y), z(z) {}
        constexpr explicit Point(float all) : x(all), y(all), z(all) {}
        Point operator+(Point o) const { return {x + o.x, y + o.y, z + o.z}; }
        Point operator-(Point o) const { return {x - o.x, y - o.y, z - o.z}; }
        Point operator*(Point o) const { return {x * o.x, y * o.y, z * o.z}; }
        Point operator*(float f) const { return {x * f, y * f, z * f}; }
        friend Point operator*(float f, Point p) { return p * f; }
        Point cross(Point o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
        float length() const { return std::sqrt(x * x + y * y + z * z); }
        Point normal() const { return *this * (1 / std::max(1e-12f, length())); }
    };

  protected:
    using Shape = std::function<Point(float, float, float)>;
    /// Where a piece is put: a place on one bone, how large it is there, and how it leans. Before him is
    /// negative y.
    struct Mount {
        uint8_t bone;
        Point at;
        float scale = 1, tilt = 0, pitch = 0;
        Point point(Point) const;
    };
    /// More of what a round piece can be: turned to the side and about its upright, and towards a box.
    struct Turned {
        float tilt = 0, yaw = 0, box = 1;
        int steps = 18;
    };
    static float raised(float v, float power);
    void loft(uint8_t bone, int steps, int rings, Ink, const Shape &);
    void oval(const Mount &, Ink, Point middle, Point radius, Turned);
    void oval(const Mount &m, Ink i, Point middle, Point radius) { oval(m, i, middle, radius, {}); }
    void bead(const Mount &, Ink, Point middle, float radius, int steps = 14);
    void rod(const Mount &, Ink, Point from, Point to, float radius);
    /// A thin tube along a line that ends where it begins. What is inside of it can still be seen.
    void loop(const Mount &, Ink, float radius, int steps, bool flat, const std::function<Point(float)> &line);
    /// A star or a heart of enamel, which looks ahead.
    void pin(const Mount &, Ink, Point middle, float radius, bool heart = false);
};
} // namespace win
