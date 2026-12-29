#pragma once
#include "World.hpp"

namespace win {
enum class DrawingMode { Auto, Brush, Pencil, Off };

// Defaults are based on the program, never a document, window title or URL.
// An extra program requires the same full identity as a Follow apps rule.
struct DrawingTools {
    DrawingMode mode = DrawingMode::Auto;
    std::map<wstring, wstring> extra;
    static constexpr size_t limit = 128;
    static int fallback(const wstring &exe, const wstring &identity);
    bool add(const wstring &identity, const wstring &label);
    bool enabled(const wstring &exe, const wstring &identity) const {
        return mode != DrawingMode::Off && (fallback(exe, identity) || extra.contains(identity));
    }
    static bool compatible(int clip) {
        switch (clip) {
        case SCIdle: case SCWalk: case SCRun: case SCSit: case SCLeft: case SCRight: case SCBoth:
        case SCRise: case SCLower: case SCListen: case SCTiptoe: case SCTrot: case SCCanter:
        case SCQuick: case SCTailChase: case SCPerk: case SCDuck: case SCGroove: case SCWonder:
            return true;
        default: return false;
        }
    }
    int tool(int automatic, int clip) const {
        if (!compatible(clip))
            return SCArtNone;
        switch (mode) {
        case DrawingMode::Auto:
            return automatic == SCArtBrush || automatic == SCArtPencil ? automatic : SCArtNone;
        case DrawingMode::Brush: return SCArtBrush;
        case DrawingMode::Pencil: return SCArtPencil;
        default: return SCArtNone;
        }
    }
    const wchar_t *description() const {
        switch (mode) {
        case DrawingMode::Auto: return L"Match the brush or pencil";
        case DrawingMode::Brush: return L"Carry a paintbrush";
        case DrawingMode::Pencil: return L"Carry a pencil";
        default: return L"Off in drawing apps";
        }
    }
};
} // namespace win
