#include "MovePad.hpp"

namespace win {
void MovePad::cancel() {
    sc_reset(engine.get());
    playing = demo = -1;
    lastTick = start = -1;
    dragging = positioned = false;
    frame = {};
    pose = {};
}

void MovePad::replay(int index) {
    if (index < 0 || index > roll)
        return;
    cancel();
    demo = index;
}

void MovePad::advance(const CatRef &who, double now, double w, double h, double scale, MoveInput input) {
    if (!who || !engine || w < 1 || h < 1 || scale <= 0) {
        cancel();
        return;
    }
    auto *c = engine.get();
    if (!pet || pet->motion() != who->motion()) {
        if (pet)
            cancel();
        sc_use_model(c, who->motion());
        pet = who;
    }
    if (lastTick > now || (demonstrating() && (input.pressed || input.wheel != 0)))
        cancel();
    const double dt = lastTick < 0 ? 0 : std::min(.08, now - lastTick);
    lastTick = now;
    // During Hang on the hind feet swing below the pointer. Move only the
    // rehearsed target up, leaving a direct drag on the user's actual point.
    const double floor = (demo == SCDragHangOn ? .55 : .725) * h;
    SCInput in{};
    in.screen = {0, 0, w * scale, h * scale};
    in.scale = scale;
    in.now = now;
    if (!positioned) {
        pointer = {w * .5, floor};
        positioned = true;
    }
    if (demonstrating()) {
        if (start < 0) {
            start = now;
            if (demo != roll)
                sc_drag_start_at(c, demo);
        }
        const double time = now - start;
        if (demo == roll) {
            pointer = {w * .5, floor};
            if (time >= .38 && time < 3.58)
                in.scroll = 1080 * dt;
            if (time > 7)
                demo = -1;
        } else {
            const double t = std::clamp((time - .34) / 2.35, 0., 1.);
            const double ease = t * t * (3 - 2 * t);
            pointer = {w * (.5 - .26 * std::cos(2 * pi * ease)), floor - .17 * h * std::sin(pi * t)};
            if (time >= .24 && time < 2.86)
                in.held = SCPrimary;
            if (time > 3.35)
                demo = -1;
        }
    } else {
        // A held button that first appears after a focus change isn't a new drag.
        if (input.pressed || dragging || input.wheel)
            pointer = input.point;
        dragging = input.held && (input.pressed || dragging);
        if (input.pressed)
            in.pressed = SCPrimary;
        if (dragging)
            in.held = SCPrimary;
        in.scroll = input.wheel;
    }
    in.pointer = {std::clamp(pointer.x, 0., w) * scale, std::clamp(pointer.y, 0., h) * scale};
    auto options = sc_defaults();
    options.size = std::max(50., std::min({137., .27 * w, .47 * h}));
    options.idleDelay = 9;
    sc_retarget(c, 2, options.size);
    frame = sc_step(c, options, in);
    sc_portrait(c, &pose);
    const int grip = sc_drag_style(c);
    playing = grip >= 0                                     ? grip
              : frame.clip == SCRoll                        ? roll
              : frame.clip == SCIdle && pose.markCount >= 4 ? dizzy
                                                            : -1;
}
} // namespace win
