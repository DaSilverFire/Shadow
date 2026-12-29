#pragma once
#include "CreatorBook.hpp"

namespace win {
// Only selection and a live pen gesture are local to this session. A change
// to a frame always goes through the same atomic history as the rest of the pet.
class FaceSequence {
    CreatorBook &book;
    const bool light;
    int channel_ = FaceArt::Eyes, track_ = SCExpressionNeutral, position_ = 0;
    struct Stroke {
        FaceFrame original;
        InkLine line;
        int channel = 0, index = 0;
        size_t room = 0;
        bool mirror = false;
    };
    std::optional<Stroke> drawing;
    bool update(FaceArt);
    bool replace(int i, FaceFrame);
  public:
    explicit FaceSequence(CreatorBook &, bool light);
    const FaceArt &art() const { return book.design().expressions; }
    const auto &frames() const { return art().frames[channel_]; }
    const FaceFrame *current() const;
    vector<int> indices() const;
    int channel() const { return channel_; }
    int track() const { return track_; }
    int position() const;
    int index() const;
    int kind() const { return art().kind(channel_); }
    FrameSelection pin() const;
    void channel(int);
    void seek(int track, int position = 0);
    bool choose(int style);
    bool reset();
    bool color(int which, std::optional<int>);
    bool insert(bool copy);
    bool erase(bool autoTrack = false);
    bool move(int delta);
    bool clear();
    bool duration(int ticks);
    bool penDown() const { return drawing.has_value(); }
    bool start(int rgb, double width, double opacity, bool erasing, bool mirror);
    bool append(const vector<InkPoint> &, double width, double height);
    void end(bool commit = true);
};
} // namespace win
