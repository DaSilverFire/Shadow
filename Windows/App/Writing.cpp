#include "Writing.hpp"
#include <uiautomation.h>

namespace win {
namespace {
Field focused(Ref<IUIAutomation> &asking) {
    if (!asking) {
        if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), asking.any())) &&
            FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), asking.any())))
            return {};
        // A program that is busy doesn't get to keep this thread.
        if (const auto patience = asking.as<IUIAutomation2>())
            patience->put_ConnectionTimeout(250), patience->put_TransactionTimeout(250);
    }
    Field f;
    Ref<IUIAutomationElement> e;
    CONTROLTYPEID kind = 0;
    int process = 0;
    if (FAILED(asking->GetFocusedElement(e.put())) || !e || FAILED(e->get_CurrentControlType(&kind)))
        return f;
    if (SUCCEEDED(e->get_CurrentProcessId(&process)) && DWORD(process) == GetCurrentProcessId()) {
        f.kind = Field::Other;
        return f;
    }
    switch (kind) {
    case UIA_EditControlTypeId:
    case UIA_DocumentControlTypeId:
    case UIA_ComboBoxControlTypeId: break;
    case UIA_ButtonControlTypeId:
    case UIA_CheckBoxControlTypeId:
    case UIA_RadioButtonControlTypeId:
    case UIA_SliderControlTypeId:
    case UIA_MenuItemControlTypeId:
    case UIA_ListItemControlTypeId:
    case UIA_TreeItemControlTypeId:
    case UIA_TabItemControlTypeId: f.kind = Field::Other; return f;
    default: return f;
    }
    BOOL secret = FALSE;
    if (SUCCEEDED(e->get_CurrentIsPassword(&secret)) && secret) {
        f.kind = Field::Secret;
        return f;
    }
    RECT r{};
    if (FAILED(e->get_CurrentBoundingRectangle(&r)) || r.right - r.left < 4 || r.bottom - r.top < 4)
        return f;
    f.kind = Field::Box;
    f.box = {double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)};
    return f;
}
} // namespace
std::function<Field()> Field::asker() {
    return [asking = std::make_shared<Ref<IUIAutomation>>()] { return focused(*asking); };
}
std::optional<SCPoint> Field::seat(SCPoint root, SCPoint pointer, double size, double k, const SCDisplay &open, bool nearText) const {
    const auto meets = [](const SCDisplay &a, const SCDisplay &b) {
        return a.left < b.left + b.width && b.left < a.left + a.width && a.top < b.top + b.height && b.top < a.top + a.height;
    };
    // Room for his ears above, his tail on either side and the little keyboard in front. Facing that,
    // the tip of his tail is further to the right.
    const double s = size * k, head = s * .56 + 6 * k, tail = s * .74 + 6 * k, top = s * 1.08 + 6 * k, base = s * .23 + 6 * k;
    const double left = open.left + head, right = open.left + open.width - tail, high = open.top + top, low = open.top + open.height - base;
    if (left >= right || high >= low)
        return {};
    const double x = std::clamp(root.x, left, right), y = std::clamp(root.y, high, low);
    const auto nearest = [&](const SCDisplay &b) {
        std::optional<SCPoint> best;
        double least = 1e18;
        for (const SCPoint p : {SCPoint{x, b.top - base}, SCPoint{x, b.top + b.height + top}, SCPoint{b.left - tail, y}, SCPoint{b.left + b.width + head, y}}) {
            // A step into the depth of the display covers more ground.
            const double cost = std::hypot(p.x - root.x, (p.y - root.y) * 1.36);
            if (p.x >= left && p.x <= right && p.y >= high && p.y <= low && cost < least)
                best = p, least = cost;
        }
        return best;
    };
    if (kind == Secret || kind == Other)
        return {};
    if (kind == Box) {
        const SCDisplay him{root.x - tail, root.y - top, 2 * tail, top + base}, tip{pointer.x, pointer.y, .01, .01};
        if (!meets(open, box) || !(meets(box, him) || meets(box, tip)))
            return {};
        if (const auto outside = nearest(box))
            return outside;
    } else if (!nearText)
        return {};
    // A page as large as the display has no outside. So he keeps the line clear that is written on.
    const double half = std::max(56 * k, s * .58);
    return nearest({pointer.x - 176 * k, pointer.y - half, 352 * k, half * 2});
}

/// What he and the thread that asks both know. It is there for as long as one of them needs it, as
/// a program that hangs may never answer.
struct WritingSpace::Asking {
    Look look; // only for the thread
    const HANDLE bell = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::mutex lock;
    bool quit = false;
    uint32_t wanted = 0, answered = 0; // which question
    Field answer;
    explicit Asking(Look l) : look(std::move(l)) {}
    ~Asking() { CloseHandle(bell); }
};
WritingSpace::WritingSpace(Look l) : asking(std::make_shared<Asking>(std::move(l))) {
    auto *his = new std::shared_ptr<Asking>(asking);
    if (const HANDLE thread = CreateThread(nullptr, 0, run, his, 0, nullptr))
        CloseHandle(thread);
    else
        delete his;
}
WritingSpace::~WritingSpace() {
    const std::lock_guard<std::mutex> hold(asking->lock);
    asking->quit = true;
    SetEvent(asking->bell);
}
DWORD WINAPI WritingSpace::run(void *raw) {
    const std::unique_ptr<std::shared_ptr<Asking>> given(static_cast<std::shared_ptr<Asking> *>(raw));
    Asking &a = **given;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(a.bell, INFINITE);
        uint32_t which = 0;
        {
            const std::lock_guard<std::mutex> hold(a.lock);
            if (a.quit)
                break;
            which = a.wanted;
        }
        const double t = now();
        const Field f = a.look();
        static const char *const kinds[] = {"nobody knows what", "a box", "nothing to write in", "a password"};
        note("somebody writes. In %s, as Windows says after %.0f ms", kinds[f.kind], 1000 * (now() - t));
        const std::lock_guard<std::mutex> hold(a.lock);
        a.answer = f, a.answered = which;
    }
    a.look = {}; // has something of Windows' own, which is gone after this
    CoUninitialize();
    return 0;
}
void WritingSpace::clear() {
    question++;
    known = asked = waiting = hidden = false;
    count_ = 0;
    lastKey = recentText = pressedAt = -1e9;
    field.reset();
    parked.reset();
}
std::optional<SCPoint> WritingSpace::step(const SCInput &in, uint32_t count, SCPoint root, double size, const SCDisplay &open, const std::function<bool()> &overText) {
    const double t = in.now, k = in.scale;
    if (in.held || in.pressed || std::abs(in.scroll) > .001 || std::hypot(in.pointer.x - near_.x, in.pointer.y - near_.y) > 4 * k || dimensions != size ||
        corner.x != open.left || corner.y != open.top) {
        const double last = pressedAt;
        clear();
        near_ = in.pointer, dimensions = size, corner = {open.left, open.top};
        if ((in.pressed | in.held) & SCPrimary) {
            pressedAt = in.pressed & SCPrimary ? t : last;
            if (overText())
                recentText = t;
        }
        previous = count, known = true;
        return {};
    }
    const uint32_t fresh = known ? count - previous : 0;
    previous = count, known = true;
    if (fresh > 0 && fresh < 40) {
        if (t - lastKey > 1.4) {
            count_ = 0;
            asked = waiting = false;
            field.reset();
            question++;
        }
        count_ += int(std::min<uint32_t>(12, fresh));
        lastKey = t;
        if (overText())
            recentText = t;
        // Asked at the second key, so that the answer is there when the fourth makes it writing.
        if (count_ >= 2 && !asked) {
            asked = waiting = true;
            start = root;
            const std::lock_guard<std::mutex> hold(asking->lock);
            asking->wanted = question;
            SetEvent(asking->bell);
        }
    }
    if (waiting) {
        const std::lock_guard<std::mutex> hold(asking->lock);
        if (asking->answered == question) {
            waiting = false;
            field = asking->answer;
            hidden = asking->answer.kind == Field::Secret;
        }
    }
    if (count_ >= 4 && field && t - lastKey < 1.4) {
        const Field f = *std::exchange(field, std::nullopt);
        if (f.kind == Field::Secret || f.kind == Field::Other)
            parked.reset();
        else if (const auto to = f.seat(start, in.pointer, size, k, open, t - recentText < 4 || t - pressedAt < 3.5))
            parked = to;
    }
    // The box is still there when somebody stops to think. He waits until the mouse is used.
    return parked;
}
} // namespace win
