#pragma once
#include "FaceSequence.hpp"
#include "Ui.hpp"

namespace win {
class CreatorRoom;
class FaceDesk {
    CreatorRoom &room;
    FaceSequence seq;
    struct Cached {
        int channel = -1;
        FaceFrame::Paper paper;
        Art art;
        void draw(Ui &, const FaceFrame &, int, Box, double opacity);
    } normal, ghost;
    bool mirrored = true, erasing = false, light = false, onion = false, second = false;
    bool loop = false, reviewing = false, captured = false, largeInk = false;
    int penColor = 0xffda8b, width = 70, opacity = 100;
    double last = 0, elapsed = 0;
    double height = 520;
    int first = 0;
    Id lastFocus = 0, lastOption = 0;
    wstring search;
    wstring title(int track) const;
    int role() const;
    void channel(Ui &, int);
    void track(Ui &, int);
    void stop();
    void choose(Ui &, int);
    void pad(Ui &, Box, bool enlarged);
    void pens(Ui &, Box, bool enlarged);
    void strip(Ui &, Box);
    double style(Ui &, Box);
    double frames(Ui &, Box);
    void options(Ui &, Box);
    void enlarged(Ui &, Box);
    void reset(Ui &, Box);
  public:
    bool designing = false;
    explicit FaceDesk(CreatorRoom &);
    bool active() const;
    int color() const;
    void setColor(Ui &, int);
    void tick(Ui &);
    void history();
    void cancelInk();
    bool drawing() const { return seq.penDown(); }
    void show(Ui &, bool);
    void confirmReset(Ui &);
    void controls(Ui &, Box);
    void dialog(Ui &, Box);
    void closePalette(Ui &);
    FrameSelection pin() const;
    bool playing() const;
    int clip() const;
    int target() const { return seq.track(); }
    double progress() const;
    bool blink() const;
};
} // namespace win
