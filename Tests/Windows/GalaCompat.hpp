// Called from GroveBridge under its private redirected test profile. Compile
// this same test with SHADOW_GALA_READER against the prior build's objects
// to make the companion GalaReader.exe. No normal desktop startup is used.
#ifdef SHADOW_GALA_READER
void oldGala(const wstring &id) {
    Library isolated(id, false);
    auto p = Prefs::load();
    auto pet = p.profile(design);
    const auto &f = pet.finish;
    need(p.cat == design && pet.nickname == L"Harbor" && pet.base == L"Shadow" &&
             pet.made == 123456 && f.eyes == 0x3579bdu && f.fabric == 0x6f2747u,
         "legacy reader retains pet identity and palette");
    need(f.hat == Hat::none && f.glasses == Eyewear::none && f.back == Back::none &&
             f.clothes == Clothes::none && f.wear == Wear::collar && f.charm == Charm::disc &&
             !f.hatDye && !f.clothDye && !f.glassDye && !f.backDye, "legacy fallback slots");
    need(p.dot.decor.trail == TipTrail::Off && p.dot.decor.click == TipClick::Stars &&
             p.dot.decor.ink == 0x83f2ffu, "legacy cursor keeps its click and ink");
    pet.nickname = L"Harbor II";
    pet.finish.hat = Hat::orange;
    p.keep(design, pet);
    p.dot.decor.intensity = 49;
    p.save();
    need(Prefs::load().profile(design) == pet, "legacy edit persisted");
}
#else
void galaBridge() {
    const auto id = Prefs::newId();
    Library isolated(id, true);
    auto p = Prefs::load();
    Profile pet;
    pet.base = L"Shadow";
    pet.nickname = L"Harbor";
    pet.made = 123456;
    auto &f = pet.finish;
    f.eyes = 0x3579bd;
    f.hat = Hat::sparkler;
    f.hatDye = 0xf84a49;
    f.clothes = Clothes::gala;
    f.clothDye = 0x6a447c;
    f.glasses = Eyewear::year;
    f.glassDye = 0xef739e;
    f.back = Back::confetti;
    f.backDye = 0xff7a41;
    f.wear = Wear::collar;
    f.charm = Charm::clock;
    f.fabric = 0x6f2747;
    p.keep(design, pet);
    p.choose(design);
    p.dot.decor.trail = TipTrail::ShootingStar;
    p.dot.decor.click = TipClick::Stars;
    p.dot.decor.ink = 0x83f2ff;
    p.save();
    auto loaded = Prefs::load();
    need(loaded.cat == design && loaded.profile(design) == pet && loaded.dot.decor == p.dot.decor,
         "save all Gala slots and Shooting star");
    const auto file = folderOf(thisFile()) + L"GalaReader.exe";
    auto command = L"\"" + file + L"\" --gala " + id;
    STARTUPINFOW info{sizeof info};
    PROCESS_INFORMATION proc{};
    need(CreateProcessW(file.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &info, &proc), "open previous reader");
    CloseHandle(proc.hThread);
    DWORD result = 1;
    const bool finished = WaitForSingleObject(proc.hProcess, 180000) == WAIT_OBJECT_0 &&
                          GetExitCodeProcess(proc.hProcess, &result);
    CloseHandle(proc.hProcess);
    need(finished && result == 0, "legacy reader saved the edited fallback");
    pet.nickname = L"Harbor II";
    f.hat = Hat::orange;
    f.hatDye.reset();
    p.dot.decor.intensity = 49;
    loaded = Prefs::load();
    need(loaded.profile(design) == pet && loaded.dot.decor == p.dot.decor,
         "old edit to one slot wins while all unrelated animation, tint and settings survive");
    f.back = Back::firework;
    f.hat = Hat::fireworks;
    loaded.keep(design, pet);
    loaded.save();
    need(Prefs::load().profile(design) == pet, "second back and head choices persist");
    pet.finish = {};
    loaded.keep(design, pet);
    loaded.dot.decor.trail = TipTrail::Ribbon;
    loaded.save();
    const auto plain = Prefs::load();
    need(plain.profile(design) == pet && plain.dot.decor == loaded.dot.decor, "take off and replace trail");
    loaded.remove(design);
    loaded.save();
    need(!Prefs::load().pets.contains(design), "the backup never recreates a deleted pet");
    std::printf("PASS build %d to prior reader and back, all 7 pieces, 4 tints, edited hat, trail, removal\n", SHADOW_BUILD);
}
#endif
