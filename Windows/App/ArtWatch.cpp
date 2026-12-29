#include "ArtWatch.hpp"
#include <uiautomation.h>
#include <oleacc.h>

namespace win {
namespace palette {
namespace {
wstring token(const wstring &input) {
    if (input.empty() || input.size() > 80)
        return {};
    auto text = input;
    CharLowerBuffW(text.data(), DWORD(text.size()));
    while (!text.empty() && (text.back() == L' ' || text.back() == L'\t'))
        text.pop_back();
    if (text.size() > 4 && text.ends_with(L")") && text.substr(text.size() - 4, 2) == L" (")
        text.resize(text.size() - 4);
    std::erase_if(text, [](wchar_t c) { return c == L' ' || c == L'_' || c == L'-'; });
    return text;
}
} // namespace

bool tools(const wstring &id) {
    const auto k = token(id);
    return k == L"tools" || k == L"toolbar" || k == L"toolpalette" || k == L"toolbox" ||
           k == L"toolsbar" || k == L"toolsidebar" || k == L"toolsgroup" || k == L"toolsribbon";
}
bool toolId(const wstring &id) {
    const auto k = token(id);
    return k.starts_with(L"tool") || k.ends_with(L"tool") || k.ends_with(L"toolbutton") ||
           k.starts_with(L"kistool");
}
Choice classify(const wstring &label) {
    auto text = token(label);
    if (text.ends_with(L"button"))
        text.resize(text.size() - 6);
    if (text.ends_with(L"tool"))
        text.resize(text.size() - 4);
    if (text.starts_with(L"tool"))
        text.erase(0, 4);
    // Exact labels only. Brush size and pencil settings are not tool changes.
    for (const auto *name : {L"brush", L"brushes", L"paint", L"paintbrush", L"drawbrush", L"airbrush",
                             L"mixerbrush", L"freehandbrush", L"watercolor", L"kistoolbrush", L"oilbrush",
                             L"watercolorbrush", L"pincel", L"pinceau", L"pinsel", L"ブラシ", L"画笔"})
        if (text == name)
            return SCArtBrush;
    for (const auto *name : {L"pencil", L"pixelpencil", L"pixelpaint", L"pen", L"drawwithpen", L"inkpen",
                             L"freeformpen", L"freehandpen", L"graphite", L"sketchpencil", L"crayon",
                             L"lápiz", L"bleistift", L"鉛筆", L"铅笔"})
        if (text == name)
            return SCArtPencil;
    for (const auto *name : {L"eraser", L"erase", L"erasebrush", L"smarterase", L"rubber", L"selection",
                             L"select", L"lasso", L"colorpicker", L"eyedropper", L"type", L"text", L"move",
                             L"arrange", L"zoom", L"crop", L"hand", L"fill", L"paintbucket", L"gradient",
                             L"colorfill", L"fillwithcolor", L"shapes", L"magnifier", L"borrador",
                             L"gomme", L"radiergummi", L"消しゴム", L"橡皮擦"})
        if (text == name)
            return SCArtNone;
    return {};
}

namespace {
bool foreground(const Target &t) {
    if (!t.window || !t.pid || t.pid == GetCurrentProcessId() || GetForegroundWindow() != t.window)
        return false;
    DWORD pid{};
    return GetWindowThreadProcessId(t.window, &pid) && pid == t.pid;
}

// COM runs off the drawing thread. Only a visible control owned by the
// original foreground process can supply a button label. Never descend into
// documents, retrieve values, inspect text, click a button or request access.
struct Buttons {
    using Element = Ref<IUIAutomationElement>;
    Target target;
    Ref<IUIAutomationTreeWalker> walker;
    double until = now() + .055;
    bool available() const { return now() < until && foreground(target); }

    Element first(const Element &e) const {
        Element result;
        if (available())
            walker->GetFirstChildElement(e.get(), result.put());
        return result;
    }
    Element next(const Element &e) const {
        Element result;
        if (available())
            walker->GetNextSiblingElement(e.get(), result.put());
        return result;
    }
    Element parent(const Element &e) const {
        Element result;
        if (available())
            walker->GetParentElement(e.get(), result.put());
        return result;
    }
    Role role(const Element &e) const {
        int process = 0;
        CONTROLTYPEID kind = 0;
        if (!available() || FAILED(e->get_CurrentProcessId(&process)) || DWORD(process) != target.pid ||
            !available() || FAILED(e->get_CurrentControlType(&kind)))
            return Role::Stop;
        switch (kind) {
        case UIA_ToolBarControlTypeId: return Role::Strip;
        case UIA_PaneControlTypeId: case UIA_GroupControlTypeId: case UIA_TabControlTypeId:
        case UIA_TabItemControlTypeId: return Role::Container;
        case UIA_ButtonControlTypeId: case UIA_RadioButtonControlTypeId:
        case UIA_CheckBoxControlTypeId: case UIA_SplitButtonControlTypeId: {
            BOOL offscreen = TRUE, secret = TRUE;
            if (available() && SUCCEEDED(e->get_CurrentIsOffscreen(&offscreen)) && !offscreen &&
                available() && SUCCEEDED(e->get_CurrentIsPassword(&secret)) && !secret)
                return Role::Button;
            break;
        }
        }
        return Role::Stop;
    }
    wstring read(const Element &e, bool identifier) const {
        if (!available())
            return {};
        BSTR field = nullptr;
        const auto hr = identifier ? e->get_CurrentAutomationId(&field) : e->get_CurrentName(&field);
        wstring value;
        if (SUCCEEDED(hr) && field && SysStringLen(field) <= 80)
            value.assign(field, SysStringLen(field));
        SysFreeString(field);
        return value;
    }
    wstring id(const Element &e) const { return read(e, true); }
    wstring label(const Element &e) const { return read(e, false); }
    bool selected(const Element &e) const {
        for (const auto prop : {UIA_SelectionItemIsSelectedPropertyId, UIA_ToggleToggleStatePropertyId,
                                UIA_LegacyIAccessibleStatePropertyId}) {
            if (!available())
                return false;
            VARIANT v{};
            bool on = false;
            if (SUCCEEDED(e->GetCurrentPropertyValueEx(prop, TRUE, &v))) {
                if (prop == UIA_SelectionItemIsSelectedPropertyId)
                    on = v.vt == VT_BOOL && v.boolVal != VARIANT_FALSE;
                else if (prop == UIA_ToggleToggleStatePropertyId)
                    on = v.vt == VT_I4 && v.lVal == ToggleState_On;
                else if (v.vt == VT_I4 || v.vt == VT_UI4)
                    on = (v.ulVal & (STATE_SYSTEM_CHECKED | STATE_SYSTEM_SELECTED)) != 0;
            }
            VariantClear(&v);
            if (on)
                return true;
        }
        return false;
    }
};

Answer read(Ref<IUIAutomation> &client, const Question &question) {
    Answer answer{question.serial};
    const auto &t = question.target;
    if (!foreground(t))
        return answer;
    if (!client) {
        if ((FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER,
                                     __uuidof(IUIAutomation), client.any())) &&
             FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                     __uuidof(IUIAutomation), client.any()))) || !client)
            return {question.serial, {}, true};
        if (auto timeouts = client.as<IUIAutomation2>()) {
            timeouts->put_ConnectionTimeout(120);
            timeouts->put_TransactionTimeout(80);
        }
    }
    Buttons controls{t};
    if (FAILED(client->get_RawViewWalker(controls.walker.put())) || !controls.walker)
        return {question.serial, {}, true};
    Walk<Buttons> scan{controls};
    Buttons::Element node;
    if (question.press) {
        const auto point = *question.press;
        // A floating window can overlap the art app. Skip even the hit
        // test if the press belongs to a different top-level window.
        if (controls.available() && GetAncestor(WindowFromPoint(point), GA_ROOT) == t.window &&
            SUCCEEDED(client->ElementFromPoint(point, node.put())))
            answer.choice = scan.press(node);
    } else if (controls.available() && SUCCEEDED(client->ElementFromHandle(t.window, node.put())))
        answer.choice = scan.selected(node);
    if (!foreground(t))
        answer.choice.reset();
    return answer;
}
} // namespace
} // namespace palette

struct ArtWatch::Worker {
    HANDLE bell = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::mutex lock;
    bool quit = false;
    std::optional<palette::Question> query;
    std::optional<palette::Answer> result;
    ~Worker() { if (bell) CloseHandle(bell); }
};
ArtWatch::~ArtWatch() {
    if (worker) {
        const std::lock_guard guard(worker->lock);
        worker->quit = true;
        SetEvent(worker->bell);
    }
}
DWORD WINAPI ArtWatch::run(void *arg) {
    const std::unique_ptr<std::shared_ptr<Worker>> ref(static_cast<std::shared_ptr<Worker> *>(arg));
    auto &w = **ref;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    Ref<IUIAutomation> client;
    while (WaitForSingleObject(w.bell, INFINITE) == WAIT_OBJECT_0) {
        std::optional<palette::Question> query;
        {
            const std::lock_guard guard(w.lock);
            if (w.quit)
                break;
            query = std::exchange(w.query, {});
        }
        if (query) {
            const auto answer = com ? palette::read(client, *query) : palette::Answer{query->serial, {}, true};
            const std::lock_guard guard(w.lock);
            if (w.quit)
                break;
            w.result = answer;
        }
    }
    client = nullptr;
    if (com)
        CoUninitialize();
    return 0;
}
void ArtWatch::follow(const Program *app) {
    palette::Target to;
    if (app)
        to = {app->window, app->process, DrawingTools::fallback(app->exe, app->identity())};
    selection.follow(to.usual ? to : palette::Target{});
}
int ArtWatch::sample(double t, POINT pointer, bool press, bool idle) {
    if (press)
        selection.press(pointer, t);
    if (worker) {
        const std::lock_guard guard(worker->lock);
        if (worker->result) {
            selection.finish(*worker->result, t);
            worker->result.reset();
        }
    }
    if (const auto query = selection.ask(t, idle)) {
        if (!worker) {
            auto w = std::make_shared<Worker>();
            auto *ref = new std::shared_ptr<Worker>(w);
            if (const HANDLE thread = w->bell ? CreateThread(nullptr, 0, run, ref, 0, nullptr) : nullptr) {
                CloseHandle(thread);
                worker = std::move(w);
            } else {
                delete ref;
                selection.finish({query->serial, {}, true}, t);
                return selection.current();
            }
        }
        const std::lock_guard guard(worker->lock);
        worker->query = *query;
        SetEvent(worker->bell);
    }
    return selection.current();
}
} // namespace win
