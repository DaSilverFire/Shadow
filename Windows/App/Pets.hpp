#pragma once
// Who there is. The catalog and portraits live in the app. Optional bodies live in the local library. The
// counterpart of CatModel on the Mac.
#include "Finish.hpp"
#include "Species.hpp"
#include "PetMesh.hpp"

namespace win {
/// One of them, ready to be posed and drawn, and dressed the way he is wanted.
struct Cat {
    std::shared_ptr<SCModel> owner; // the same for all who only wear something else
    SCModel *model = nullptr;
    std::shared_ptr<SCModel> actor;
    // The authored actor borrows its guide. Destroy it before releasing either source.
    Animations animations;
    std::shared_ptr<SCModel> authored;
    std::shared_ptr<const BoundMesh> imported;
    wstring modelId;
    SCModel *motion() const { return authored ? authored.get() : actor ? actor.get() : model; }
    SCSpecies movement() const { return actor ? sc_model_species(actor.get()) : family; }
    bool costumesAllowed() const { return !imported && movement() == family; }
    wstring name; // of his file. What he is called is up to whoever has him
    /// Another one for every pet that is opened or dressed. An address in memory is used again.
    uint64_t serial = another();
    uint64_t body = serial; // the same for all who only wear something else
    /// What a page of his is painted in. It goes with his eyes.
    std::array<float, 3> eye{1.f, .8235f, .3412f};
    /// The line around him is the pale one, which he only needs where it is dark.
    bool paleLine = true, painted = true; // as he is dressed, and as he was painted
    SCSpecies family = SCSpeciesCat;
    bool dog = false; // canine rig (including foxes)
    bool previousBody = false;
    int waitStyle(SCWaitStyle request, bool reduced) const {
        return sc_wait_style(imported ? nullptr : model, request, reduced);
    }
    bool dachshund() const { return waitStyle(SCWaitChase, false) == SCWaitLongDog; }
    bool longEars() const { return (family == SCSpeciesRabbit && name != L"Maple" && name != L"Pip") || name == L"Dune" || name == L"Radar" || family == SCSpeciesSquirrel; }
    std::array<double, 4> nose{0, -1.244, 1.322, 1};
    Finish finish;
    Trim trim;
    static uint64_t another() {
        static std::atomic<uint64_t> last{0};
        return ++last;
    }
};
using CatRef = std::shared_ptr<const Cat>;
/// Project a facial anchor through the current head pose and camera. A turned-away face is hidden.
std::optional<SCPoint> projectFace(const SCPortrait &, SCPoint root, const std::array<double, 4> &rest, double minimumFacing = .32);
/// In the head's rest space. The tennis ball and a dream droplet follow the same lip.
std::array<double, 4> mouthRest(const Cat &);
/// The same one in other colours, or with something else on.
CatRef dressed(const CatRef &, const Finish &);

/// Where to find each of them, before any is opened.
struct CatFile {
    wstring name;
    Resource inside; // in the .exe
    wstring path;    // or next to it
    Resource face;   // a PNG
    std::array<float, 3> eye{1.f, .8235f, .3412f};
    const wchar_t *breed = L""; // nothing for Shadow
    SCSpecies family = SCSpeciesCat;
    /// How far down his face is in a round picture of it. Short and folded ears leave more room above.
    double brow = .64;

    /// Opens him, which takes a moment. For as long as anybody has him, all get the same one.
    CatRef open() const;
    /// The same, but he is fetched on a thread of its own. Nothing until he is there.
    CatRef fetch() const;
    /// False once it is known that his file can't be read.
    bool opens() const;
    bool matches(const CatRef &) const;
    bool available() const;
    static void invalidate(const wstring &);
    static const vector<CatFile> &all(); // Shadow first, then the others by name
    static const CatFile *named(const wstring &); // or Shadow
    static vector<const CatFile *> kind(SCSpecies);
};
} // namespace win
