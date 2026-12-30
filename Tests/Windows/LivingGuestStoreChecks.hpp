#pragma once
#include "LivingGuestStore.hpp"
#include "UpdatePackage.hpp"
#include <filesystem>
#include <set>
#include <stdexcept>

namespace win {
inline void livingGuestStoreChecks(const wstring &privateFolder, const wstring &creatorSamples) {
    namespace fs = std::filesystem;
    using Store = LivingGuestStore;
    int checks = 0;
    const auto check = [&](bool ok, const char *what) {
        if (!ok) throw std::runtime_error(std::string("Visitor store ") + what);
        ++checks;
    };
    const auto rejects = [&](auto operation, const char *what) {
        bool failed = false;
        try { operation(); } catch (const std::exception &) { failed = true; }
        check(failed, what);
    };
    const fs::path fixture(privateFolder), examples(creatorSamples);
    const auto root = fixture / L"Guest Store";
    const auto visitors = root / L"Visitors";
    check(fixture.is_absolute() && examples.is_absolute() && fs::create_directory(root),
          "use fresh, absolute test paths");
    const auto directory = root.wstring();
    const auto file = [&](const wstring &id) { return visitors / (id + L".shadowpet"); };
    const auto receipt = [&](const wstring &id) { return visitors / (id + L".visitor"); };
    const auto missing = [&](const wstring &id) {
        rejects([&] { Store::open(id, directory); }, "unexpected readable visitor");
        check(!Store::remove(id, directory), "unexpected removable visitor");
    };
    const auto testID = Prefs::newId();
    check(Store::valid(testID), "generated token");
    missing(testID);
    for (const auto &id : vector<wstring>{L"", L"custom-00000000-0000-0000-0000-000000000000",
             L"Shadow", testID + L".shadowpet", L"../" + testID, L"C:\\" + testID,
             testID.substr(1), testID + L":data", testID + L" ", L"guest-" + testID.substr(7)}) {
        check(!Store::valid(id), "rejected malformed ID");
        missing(id);
    }
    for (size_t i = 0; i < testID.size(); ++i) {
        auto invalid = testID;
        invalid[i] = i % 2 ? L'\\' : L'\0';
        check(!Store::valid(invalid), "token alphabet and separators");
    }
    check(!fs::exists(visitors), "lookups leave no directories");
    std::set<wstring> tokens;
    for (const auto *sample : {L"Nova", L"Juliet", L"Bramley", L"Maple tea"}) {
        const auto src = (examples / L"Details" / (wstring(sample) + L".shadowpet")).wstring();
        const auto original = exchange::readBytes(src);
        const auto guest = exchange::read(src, SCSpeciesCat);
        const auto token = Store::keep(guest, directory);
        check(Store::valid(token) && tokens.insert(token).second, "distinct private token");
        check(fs::is_regular_file(file(token)) && fs::is_regular_file(receipt(token)), "private files");
        const auto reopened = Store::open(token, directory);
        check(reopened.pet && reopened.profile == guest.profile &&
                  reopened.profile.finish.creator->recipeVersion() == 4, "version 4 guest round trip");
        const auto stamp = exchange::readBytes(receipt(token).wstring());
        check(stamp.find('/') == std::string::npos && stamp.find('\\') == std::string::npos &&
                  stamp.find(narrow(sample)) == std::string::npos, "receipt carries no path or pet name");
        check(Store::remove(token, directory) && !fs::exists(file(token)) && !fs::exists(receipt(token)),
              "discard one private copy");
        missing(token);
        check(exchange::readBytes(src) == original, "original never changed");
    }
    const auto src = (examples / L"Details" / L"Nova.shadowpet").wstring();
    const auto original = exchange::readBytes(src);
    auto recipe = exchange::read(src, SCSpeciesCat);
    const auto first = Store::keep(recipe, directory);
    const auto second = Store::keep(recipe, directory);
    check(first != second && Store::remove(first, directory) &&
              Store::open(second, directory).profile == recipe.profile, "separate visits to the same pet");
    const auto alias = root / L"Link.shadowpet";
    const bool hardlink = CreateHardLinkW(alias.c_str(), file(second).c_str(), nullptr) != 0;
    if (hardlink) {
        missing(second);
        check(fs::exists(file(second)) && fs::exists(alias) && DeleteFileW(alias.c_str()),
              "reject hard-linked copy and preserve both links");
    }
    check(Store::remove(second, directory), "removal after unlink");
    const auto meshSample = examples / L"Acorn.shadowpet";
    PetDraft mesh;
    if (fs::is_regular_file(meshSample))
        mesh = exchange::read(meshSample.wstring(), SCSpeciesCat);
    else {
        // Same tiny geometry fixture as PetFiles.cpp, never a path to a user's model.
        mesh.mesh = exchange::readObj("v -1 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 1\nv 0 0 1 0 0 1\n"
                                      "f -4 -3 -2\nf -3 -4 -1\n");
        mesh.profile.base = L"Shadow";
        mesh.profile.nickname = L"Gem";
        mesh.profile.fit = ModelFit{SCBindSolid};
        mesh = exchange::complete(std::move(mesh));
    }
    const auto withModel = Store::keep(mesh, directory);
    const auto back = Store::open(withModel, directory);
    check(mesh.mesh && back.mesh && back.pet && back.pet->imported && back.profile == mesh.profile &&
              back.mesh->triangles == mesh.mesh->triangles &&
              back.mesh->vertices.size() == mesh.mesh->vertices.size(), "self-contained mesh recovery");
    check(Store::remove(withModel, directory), "self-contained mesh removal");
    check(fs::is_empty(visitors), "no abandoned temporary files");

    auto invalid = recipe;
    invalid.profile.base = L"../Missing";
    rejects([&] { Store::keep(invalid, directory); }, "invalid recipe accepted");
    check(fs::is_empty(visitors), "invalid recipe produced a guest file");
    rejects([&] { Store::keep(recipe, L"relative"); }, "relative root");
    rejects([&] { Store::keep(recipe, (root / L".." / L"Escape").wstring()); }, "parent traversal");
    check(!fs::exists(fixture / L"Escape"), "invalid parent not created");
    const auto foreign = Prefs::newId();
    exchange::write(file(foreign).wstring(), recipe.profile, {});
    const auto bytes = exchange::readBytes(file(foreign).wstring());
    missing(foreign);
    check(exchange::readBytes(file(foreign).wstring()) == bytes, "unowned valid file preserved");
    const auto replaced = Store::keep(recipe, directory);
    auto other = recipe.profile;
    other.nickname = L"Replacement";
    exchange::write(file(replaced).wstring(), other, {}, true);
    missing(replaced);
    check(exchange::read(file(replaced).wstring(), SCSpeciesCat).profile.nickname == other.nickname,
          "different valid file under the same token preserved");
    const auto edited = Store::keep(recipe, directory);
    {
        // Change a single byte without changing the file identity or length.
        updates::Handle copy(CreateFileW(file(edited).c_str(), GENERIC_WRITE, 0, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        DWORD wrote = 0;
        check(copy && WriteFile(copy.h, "!", 1, &wrote, nullptr) && wrote == 1,
              "test changed content in place");
    }
    missing(edited);
    check(exchange::readBytes(file(edited).wstring()).front() == '!', "changed content was not removed");
    const auto tainted = Store::keep(recipe, directory);
    const auto bad = std::string("..\\NotAVisitor.shadowpet");
    exchange::saveBytes(receipt(tainted).wstring(), bad.data(), bad.size(), true);
    missing(tainted);
    check(fs::exists(file(tainted)) && exchange::readBytes(src) == original, "receipt is never a path");

    const auto bridge = root / L"Redirect", target = root / L"Other";
    check(fs::create_directory(target), "link fixture");
    // Some isolated Windows runners do not implement symlinks or permit
    // their creation. Never request a privilege change to enable this case.
    const bool created = CreateSymbolicLinkW(bridge.c_str(), target.c_str(),
                                            SYMBOLIC_LINK_FLAG_DIRECTORY | 0x2) != FALSE;
    const auto attrs = created ? GetFileAttributesW(bridge.c_str()) : INVALID_FILE_ATTRIBUTES;
    const bool reparse = attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT);
    if (reparse) {
        rejects([&] { Store::keep(recipe, bridge.wstring()); }, "directory redirection");
        check(fs::is_empty(target), "no files created through a redirected root");
    }
    std::printf("PASS %d visitor store checks, four v4 designs, mesh, duplicate invitations, original "
                "and replacement protection. Hard links %s. Directory redirection %s.\n",
                checks, hardlink ? "checked" : "unavailable", reparse ? "checked" : "unavailable");
}
} // namespace win
