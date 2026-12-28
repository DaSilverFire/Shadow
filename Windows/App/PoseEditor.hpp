#pragma once
#include "Pages.hpp"
#include "PetFraming.hpp"

namespace win {
// A separate transaction within the pet draft. Only Apply hands it back to
// Customize, and the outer Create / Done still owns persistence.
class PoseEditor {
    Profile profile;
    MeshRef mesh;
    CatRef original, dressed;
    Framing framing;
    Home scenery;
    int scene;
    PoseBook book;
    std::deque<PoseBook> before, after;
    std::future<Animations> incoming;
    double yaw, yawFrom = 0, xFrom = 0, speed = 1, last = 0;
    bool comparing = false, playing = false, turning = false, rename = false;
    int zone = 0;
    Id adjusting = 0;
    wstring proposed, notice, error;
    void seek(double t);
    void update(const PoseBook &);
    void edit(const std::function<void(PoseBook &)> &, Id drag = 0);
    void history(bool undo);
    void takes(Ui &, House &, Box);
    void controls(Ui &, House &, Box);
    void preview(Ui &, Studio &, House &, Box);
    void timeline(Ui &, Box);

  public:
    PoseEditor(const CatRef &, const Profile &, const MeshRef &, double, int scene);
    enum Result { Editing, Apply, Cancel };
    Result draw(Ui &, Studio &, House &, Box, vector<Box> &top);
    const Animations &actions() const { return profile.animations; }
    const CatRef &pet() const { return dressed; }
    int slot() const { return book.slot; }
    void importFile(const wstring &);
};
} // namespace win
