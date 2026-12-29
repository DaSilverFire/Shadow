#include "SetAccess.hpp"

namespace win {
namespace {
class Reader final : public IAccessible {
    std::shared_ptr<SetAccess> view;
    ULONG refs = 1;
    LONG count() const { return LONG(view->items.size()); }
    bool valid(VARIANT v) const { return v.vt == VT_I4 && v.lVal >= 0 && v.lVal <= count(); }
    const Ui::Control &item(LONG n) const { return view->items[size_t(n - 1)]; }
    HRESULT move(VARIANT v, bool invoke) {
        if (!valid(v) || !v.lVal) return E_INVALIDARG;
        const auto &c = item(v.lVal);
        if (!c.enabled || !view->window) return S_FALSE;
        return PostMessageW(view->window, SetAccess::request, WPARAM(c.key), invoke) ? S_OK : E_FAIL;
    }
    static HRESULT number(VARIANT *v, LONG n) {
        if (!v) return E_POINTER;
        VariantInit(v);
        v->vt = VT_I4;
        v->lVal = n;
        return S_OK;
    }
    static HRESULT text(BSTR *s, const wchar_t *value = nullptr) {
        if (!s) return E_POINTER;
        *s = value ? SysAllocString(value) : nullptr;
        return !value ? S_FALSE : *s ? S_OK : E_OUTOFMEMORY;
    }
  public:
    explicit Reader(std::shared_ptr<SetAccess> v) : view(std::move(v)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        if (iid != IID_IUnknown && iid != IID_IDispatch && iid != IID_IAccessible) return E_NOINTERFACE;
        *p = static_cast<IAccessible *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto left = --refs;
        if (!left) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT *n) override {
        if (!n) return E_POINTER;
        *n = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override { return DISP_E_UNKNOWNNAME; }
    HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS *, VARIANT *, EXCEPINFO *, UINT *) override {
        return DISP_E_MEMBERNOTFOUND;
    }
    HRESULT STDMETHODCALLTYPE get_accParent(IDispatch **p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        return view->window ? AccessibleObjectFromWindow(view->window, OBJID_WINDOW, IID_IDispatch, (void **)p) : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE get_accChildCount(LONG *n) override {
        if (!n) return E_POINTER;
        *n = count();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_accChild(VARIANT v, IDispatch **p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        return valid(v) ? S_FALSE : E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE get_accName(VARIANT v, BSTR *s) override {
        if (!valid(v)) return E_INVALIDARG;
        return text(s, v.lVal ? item(v.lVal).name.c_str() : L"Shadow");
    }
    HRESULT STDMETHODCALLTYPE get_accRole(VARIANT v, VARIANT *r) override {
        if (!valid(v)) return E_INVALIDARG;
        if (!v.lVal) return number(r, ROLE_SYSTEM_CLIENT);
        switch (item(v.lVal).role) {
        case Ui::Role::Tab: return number(r, ROLE_SYSTEM_PAGETAB);
        case Ui::Role::Check: return number(r, ROLE_SYSTEM_CHECKBUTTON);
        case Ui::Role::Option: return number(r, ROLE_SYSTEM_RADIOBUTTON);
        case Ui::Role::Edit: return number(r, ROLE_SYSTEM_TEXT);
        case Ui::Role::Slider: return number(r, ROLE_SYSTEM_SLIDER);
        default: return number(r, ROLE_SYSTEM_PUSHBUTTON);
        }
    }
    HRESULT STDMETHODCALLTYPE get_accState(VARIANT v, VARIANT *r) override {
        if (!valid(v)) return E_INVALIDARG;
        if (!v.lVal) return number(r, count() ? 0 : STATE_SYSTEM_INVISIBLE);
        const auto &c = item(v.lVal);
        LONG state = c.enabled ? STATE_SYSTEM_FOCUSABLE : STATE_SYSTEM_UNAVAILABLE;
        if (c.focused) state |= STATE_SYSTEM_FOCUSED;
        if (c.role == Ui::Role::Tab)
            state |= STATE_SYSTEM_SELECTABLE | (c.checked ? STATE_SYSTEM_SELECTED : 0);
        else if (c.checked)
            state |= STATE_SYSTEM_CHECKED;
        return number(r, state);
    }
    HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT *r) override {
        if (!r) return E_POINTER;
        for (LONG i = 1; i <= count(); ++i)
            if (item(i).focused) return number(r, i);
        VariantInit(r);
        return S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT *r) override {
        if (!r) return E_POINTER;
        for (LONG i = 1; i <= count(); ++i)
            if (item(i).role == Ui::Role::Tab && item(i).checked) return number(r, i);
        VariantInit(r);
        return S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT v, BSTR *s) override {
        if (!valid(v)) return E_INVALIDARG;
        if (!v.lVal) return text(s);
        const auto &c = item(v.lVal);
        if (c.role == Ui::Role::Edit || c.role == Ui::Role::Slider) return text(s, L"Focus");
        return text(s, c.role == Ui::Role::Check ? (c.checked ? L"Uncheck" : L"Check") :
                       c.role == Ui::Role::Button ? L"Press" : L"Select");
    }
    HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT v) override { return move(v, true); }
    HRESULT STDMETHODCALLTYPE accSelect(LONG flags, VARIANT v) override {
        if (!(flags & (SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION))) return E_INVALIDARG;
        return move(v, (flags & SELFLAG_TAKESELECTION) != 0);
    }
    HRESULT STDMETHODCALLTYPE accLocation(LONG *x, LONG *y, LONG *w, LONG *h, VARIANT v) override {
        if (!x || !y || !w || !h) return E_POINTER;
        if (!valid(v)) return E_INVALIDARG;
        POINT pt{};
        if (!view->window || !ClientToScreen(view->window, &pt)) return S_FALSE;
        if (!v.lVal) {
            RECT rect{};
            if (!GetClientRect(view->window, &rect)) return S_FALSE;
            *x = pt.x; *y = pt.y; *w = rect.right; *h = rect.bottom;
        } else {
            const auto &b = item(v.lVal).box;
            const auto px = [&](double n) { return LONG(std::lround(n * view->scale)); };
            *x = pt.x + px(b.x); *y = pt.y + px(b.y); *w = px(b.w); *h = px(b.h);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE accHitTest(LONG x, LONG y, VARIANT *r) override {
        if (!r) return E_POINTER;
        VariantInit(r);
        LONG l, t, w, h;
        for (LONG i = count(); i >= 0; --i) {
            VARIANT v;
            number(&v, i);
            if (accLocation(&l, &t, &w, &h, v) == S_OK && x >= l && x < l + w && y >= t && y < t + h)
                return number(r, i);
        }
        return S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE accNavigate(LONG dir, VARIANT from, VARIANT *r) override {
        if (!r) return E_POINTER;
        VariantInit(r);
        if (!valid(from)) return E_INVALIDARG;
        LONG target = 0;
        if (dir == NAVDIR_FIRSTCHILD && !from.lVal) target = 1;
        else if (dir == NAVDIR_LASTCHILD && !from.lVal) target = count();
        else if (dir == NAVDIR_NEXT && from.lVal) target = from.lVal + 1;
        else if (dir == NAVDIR_PREVIOUS && from.lVal) target = from.lVal - 1;
        return target > 0 && target <= count() ? number(r, target) : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE get_accValue(VARIANT, BSTR *s) override { return text(s); }
    HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR *s) override { return text(s); }
    HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR *s) override { return text(s); }
    HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR *s, VARIANT, LONG *n) override { if (n) *n = 0; return text(s); }
    HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR *s) override { return text(s); }
    HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) override { return E_NOTIMPL; }
};
} // namespace

void SetAccess::update(HWND host, double factor, const vector<Ui::Control> &next) {
    if (next.empty() && items.empty()) return;
    const auto old = std::move(items);
    items = next;
    scale = factor;
    window = items.empty() ? nullptr : host;
    if (!host) return;
    const bool changed = old.size() != items.size() ||
        !std::equal(old.begin(), old.end(), items.begin(), [](const auto &a, const auto &b) { return a.key == b.key; });
    if (changed)
        NotifyWinEvent(EVENT_OBJECT_REORDER, host, OBJID_CLIENT, CHILDID_SELF);
    for (size_t i = 0; i < items.size(); ++i) {
        const auto &c = items[i];
        if (!changed && c.name != old[i].name)
            NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, host, OBJID_CLIENT, LONG(i + 1));
        if (!changed && (c.checked != old[i].checked || c.enabled != old[i].enabled))
            NotifyWinEvent(EVENT_OBJECT_STATECHANGE, host, OBJID_CLIENT, LONG(i + 1));
        if (c.focused && (changed || !old[i].focused))
            NotifyWinEvent(EVENT_OBJECT_FOCUS, host, OBJID_CLIENT, LONG(i + 1));
    }
}
IAccessible *SetAccess::reader() { return new Reader(shared_from_this()); }
LRESULT SetAccess::object(WPARAM key) {
    auto *provider = reader();
    const auto result = LresultFromObject(IID_IAccessible, key, provider);
    provider->Release();
    return result;
}
} // namespace win
