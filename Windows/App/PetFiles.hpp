#pragma once
#include "Prefs.hpp"
#include "PetMesh.hpp"

namespace win {
struct PetDraft {
    Profile profile;
    MeshRef mesh;
    CatRef pet;
};
// Keep the validated recipe during restoration. Never reopen the user's
// path after waiting for a download: its contents may have changed.
struct MissingBody : std::runtime_error {
    PetDraft draft;
    explicit MissingBody(PetDraft d) : std::runtime_error("Get " + narrow(d.profile.base) + " in Pets to open this design."), draft(std::move(d)) {}
};
namespace exchange {
PetDraft complete(PetDraft result);
std::string readBytes(const wstring &);
std::string encodeMesh(const PetMesh &);
MeshRef decodeMesh(const std::string &);
SCSpecies species(const std::string &);
PetDraft read(const wstring &path, SCSpecies starting, std::optional<SCSpecies> overrideMovement = {}, bool geometryOnly = false);
PetDraft importPet(const wstring &path, const Prefs &, bool geometryOnly = false);
void write(const wstring &path, const Profile &, const MeshRef &, bool replace = false);
void store(const wstring &id, const MeshRef &, const wstring &directory = {});
MeshRef stored(const wstring &id, const wstring &directory = {});
void forget(const wstring &id, const wstring &directory = {});
std::string guide();
int command(int argc, wchar_t **argv);
void saveBytes(const wstring &, const void *, size_t, bool replace);
}
/// Throws on a missing model. The caller decides how to report that and
/// retains a working template while an unavailable model is replaced.
CatRef customized(const CatRef &base, const Profile &profile, const MeshRef &mesh);
CatRef forProfile(const CatRef &base, const Profile &profile, const wstring &id, const wstring &directory = {});
} // namespace win
