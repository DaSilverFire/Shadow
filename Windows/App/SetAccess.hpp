#pragma once
#include "Ui.hpp"
#include <oleacc.h>

namespace win {
// The turntable is a Direct2D surface. Expose the set picker as simple
// MSAA children of its existing window, without covering it with controls.
struct SetAccess : std::enable_shared_from_this<SetAccess> {
    static constexpr UINT request = WM_APP + 42;
    HWND window = nullptr;
    double scale = 1;
    vector<Ui::Control> items;
    void update(HWND, double, const vector<Ui::Control> &);
    IAccessible *reader();
    LRESULT object(WPARAM);
};
} // namespace win
