#pragma once
#include "Drawing.hpp"
#include <optional>

namespace win {
// The UIA reader is linked only into the regular desktop build. Its protocol
// exposes toolbar roles, button identifiers and selection, never text fields,
// window names, document children or pixels.
namespace palette {
enum class Role { Stop, Container, Strip, Button };
using Choice = std::optional<int>; // None is an intentional answer, nullopt means unknown.
Choice classify(const wstring &label);
bool tools(const wstring &id);
bool toolId(const wstring &id);

// The production reader and the test double use this same bounded walk.
// Stop at documents, edit fields and unrelated child windows. A non-toolbar
// button needs an explicit tool identifier before it can be a direct hit.
template<class Reader> struct Walk {
    using Element = typename Reader::Element;
    Reader &r;
    int remaining = 80;
    Choice identify(const Element &e, const wstring &id) const {
        if (const auto tool = classify(id))
            return tool;
        return classify(r.label(e));
    }
    Choice press(const Element &e) {
        if (!e || !r.available() || r.role(e) != Role::Button)
            return {};
        const auto id = r.id(e);
        if (toolId(id))
            if (const auto tool = classify(id))
                return tool;
        auto node = e;
        for (int up = 0; up < 5 && r.available(); ++up) {
            node = r.parent(node);
            if (!node)
                break;
            const auto role = r.role(node);
            if (role == Role::Strip || (role == Role::Container && tools(r.id(node))))
                return identify(e, id);
            if (role != Role::Container)
                break;
        }
        return {};
    }
    Choice selected(const Element &root, int depth = 0, bool toolbar = false) {
        if (!root || !r.available() || depth >= 6 || remaining <= 0)
            return {};
        int left = toolbar ? 48 : 24;
        for (auto e = r.first(root); e && left-- > 0 && remaining-- > 0 && r.available(); e = r.next(e)) {
            const auto kind = r.role(e);
            if (kind == Role::Strip || kind == Role::Container) {
                const bool inside = toolbar || kind == Role::Strip || tools(r.id(e));
                if (auto result = selected(e, depth + 1, inside))
                    return result;
            } else if (toolbar && kind == Role::Button && r.selected(e)) {
                if (auto result = identify(e, r.id(e)))
                    return result;
            }
            if (remaining <= 0 || !r.available())
                break;
        }
        return {};
    }
};

struct Target {
    HWND window = nullptr;
    DWORD pid = 0;
    int usual = SCArtNone;
    bool operator==(const Target &) const = default;
};
struct Question {
    Target target;
    uint64_t serial = 0;
    std::optional<POINT> press;
};
struct Answer {
    uint64_t serial = 0;
    Choice choice;
    bool unavailable = false;
};

// Only one request in flight. An app change, a disabled setting or a new
// click invalidates the old result. Keep just the newest pending press.
class Selection {
    Target target;
    uint64_t serial = 0;
    std::optional<POINT> pressed;
    double next = 0, retry = 0;
    bool waiting = false;
    int tool = SCArtNone;

  public:
    int current() const { return tool; }
    bool pending() const { return waiting || pressed.has_value(); }
    void follow(Target to) {
        if (target == to)
            return;
        ++serial;
        target = to;
        pressed.reset();
        tool = to.usual;
        next = retry = 0;
    }
    void press(POINT p, double t) {
        if (!target.usual || !std::isfinite(t) || t < retry)
            return;
        ++serial;
        pressed = p;
    }
    std::optional<Question> ask(double t, bool idle) {
        if (!target.usual || !target.window || !target.pid || waiting || !std::isfinite(t) ||
            (!pressed && (!idle || t < next)))
            return {};
        next = t + .85;
        waiting = true;
        return Question{target, serial, std::exchange(pressed, {})};
    }
    void finish(const Answer &a, double t) {
        waiting = false;
        if (serial != a.serial)
            return;
        if (a.unavailable)
            retry = next = t + 15;
        else if (a.choice && (*a.choice == SCArtNone || *a.choice == SCArtBrush || *a.choice == SCArtPencil))
            tool = *a.choice;
    }
};
} // namespace palette

class ArtWatch {
    struct Worker;
    std::shared_ptr<Worker> worker;
    palette::Selection selection;
    static DWORD WINAPI run(void *);

  public:
    ~ArtWatch();
    void follow(const Program *app);
    int sample(double t, POINT pointer, bool press, bool idle);
    bool pending() const { return selection.pending(); }
};
} // namespace win
