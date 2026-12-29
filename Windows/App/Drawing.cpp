#include "Drawing.hpp"

namespace win {
int DrawingTools::fallback(const wstring &exe, const wstring &identity) {
    // Program::from folds both parts to lower case. Do not guess from
    // substrings, browser names, launchers or arbitrary "paint" windows.
    if (identity == L"app:microsoft.paint_8wekyb3d8bbwe!app" ||
        identity == L"app:microsoft.mspaint_8wekyb3d8bbwe!microsoft.mspaint")
        return SCArtBrush;
    for (const auto *name : {L"illustrator.exe", L"inkscape.exe", L"aseprite.exe", L"pixelorama.exe",
                             L"libresprite.exe", L"piskel.exe", L"pencil2d.exe", L"pixelstudio.exe"})
        if (exe == name)
            return SCArtPencil;
    for (const auto *name : {L"mspaint.exe", L"paintdotnet.exe", L"krita.exe", L"photoshop.exe",
                             L"photoshop (beta).exe", L"clipstudiopaint.exe", L"sketchbook.exe",
                             L"sketchbookpro.exe", L"affinityphoto.exe", L"affinityphoto2.exe",
                             L"affinitydesigner.exe", L"affinitydesigner2.exe", L"firealpaca.exe",
                             L"medibangpaintpro.exe", L"ibispaint.exe", L"mypaint.exe", L"sai.exe",
                             L"sai2.exe", L"gimp.exe", L"gimp-2.10.exe", L"gimp-3.0.exe", L"gimp-3.2.exe"})
        if (exe == name)
            return SCArtBrush;
    return SCArtNone;
}
bool DrawingTools::add(const wstring &identity, const wstring &label) {
    if (extra.size() >= limit || !Program::validId(identity))
        return false;
    const auto slash = identity.find_last_of(L'\\');
    const auto exe = slash == wstring::npos ? wstring{} : identity.substr(slash + 1);
    if (fallback(exe, identity))
        return false;
    auto name = (label.empty() ? (exe.empty() ? identity.substr(4) : exe) : label).substr(0, 500);
    for (auto &ch : name)
        if (ch < L' ')
            ch = L' ';
    return extra.try_emplace(identity, std::move(name)).second;
}
} // namespace win
