#pragma once

void setFiles(Studio &studio, const fs::path &out) {
    const int before = checks;
    int files = 0, singles = 0;
    const auto save = [&](const Profile &p, bool full) {
        const auto path = (out / (L"Set-" + std::to_wstring(++files) + L".shadowpet")).wstring();
        exchange::write(path, p, {});
        const auto bytes = exchange::readBytes(path);
        test((bytes.find("\"memeKey\"") != std::string::npos) == full &&
             (bytes.find("\"setPieces\"") != std::string::npos) != full, "one wearable format at a time");
        const auto read = exchange::read(path, SCSpeciesFox);
        test(read.profile == p && read.pet->name == p.base && read.pet->movement() == p.movement.value_or(read.pet->family),
             "all mixed fields preserved");
        test(exchange::readBytes(path) == bytes, "opening must leave the original alone");
        return read;
    };
    for (const auto &style : costumes) {
        Profile p;
        p.base = speciesInfo(style.family).favorite;
        p.nickname = L"Pep \U0001f43e";
        p.favorite = Greeting::Hop;
        p.finish.hat = Hat::crown;
        p.finish.clothes = Clothes::knit;
        p.finish.clothDye = 0x2e7061;
        p.finish.wear = Wear::scarf;
        p.finish.coat = 0x654321;
        auto &f = p.finish;
        const auto plain = f;
        f.wearMeme(&style);
        f.ownMemeCoat = f.regularReaction = true;
        test(save(p, true).pet->finish.setAction() == style.kind, "legacy full set");
        const auto needed = selection(sc_set_all(style.kind));
        f.wearMeme(nullptr);
        for (int i = 0; i <= SCSetNeck; ++i) {
            const auto name = sc_set_piece_name(style.kind, i);
            test(bool(name) == bool(needed[i]) && bool(needed[i]) == f.equip(i, &style), "offered slots only");
            if (!name) continue;
            ++singles;
            f.ownMemeCoat = f.regularReaction = true;
            const auto part = save(p, false);
            test(part.pet->finish.pieces[i] == style.kind &&
                 part.pet->finish.setAction() == sc_set_complete(parts(part.pet->finish.pieces)), "derived single-piece action");
            const auto shown = f.appearance(style.family);
            if (i != SCSetClothes)
                test(shown.clothes == plain.clothes && shown.clothDye == plain.clothDye, "unrelated jacket");
            if (i != SCSetNeck)
                test(shown.wear == plain.wear, "unrelated neckwear");
            if (i == SCSetHead || i == SCSetDetail)
                test(shown.hat == Hat::none, "no conflicting hat");
            f.equip(i, nullptr);
            test(f == plain, "last piece restores underlying outfit and clears flags");
        }
        for (int i = 0; i <= SCSetNeck; ++i)
            if (needed[i]) f.equip(i, &style);
        test(f.setAction() == style.kind && !f.meme, "complete mixed set");
        test(save(p, false).pet->finish.setAction() == style.kind, "reopened mixed greeting");
        const auto suspended = f;
        p.movement = style.family == SCSpeciesCat ? SCSpeciesOtter : SCSpeciesCat;
        const auto mixed = save(p, false);
        test(!mixed.pet->finish.hasSet() && !mixed.pet->costumesAllowed() && mixed.profile.finish == suspended,
             "different movement suppresses and retains pieces");
        p.movement = {};
        test(customized(mixed.pet, p, {})->finish == suspended, "restore suspended set");
    }

    Profile p;
    p.nickname = L"Pep";
    p.base = L"Shadow";
    auto &f = p.finish;
    f.coat = 0xac715c;
    f.equip(SCSetHead, costume(L"cheer"));
    f.equip(SCSetClothes, costume(L"bongo"));
    const auto pep = save(p, false);
    test(!f.setAction() && f.appearance(SCSpeciesCat).coat == f.coat && f.appearance(SCSpeciesCat).clothDye == 0x1a9994,
         "incomplete outfit keeps body color and takes the Bongo jacket");
    f.equip(SCSetClothes, costume(L"cheer"));
    test(f.setAction() == SCFlourishCheer, "complete Clap Club");
    test(save(p, false).pet->finish.setAction() == SCFlourishCheer, "restore Happy Claps");
    f.equip(SCSetHead, costume(L"gnarp"));
    const auto other = save(p, false);
    test(!f.setAction(), "missing jewel and jacket");
    const auto one = pose(studio, *pep.pet, SCIdle, -.31, .19);
    const auto two = pose(studio, *other.pet, SCIdle, -.31, .19);
    const auto again = pose(studio, *pep.pet, SCIdle, -.31, .19);
    test(one != two && ThumbnailDifference(one, again, side).matches(), "mixed accessory buffers retain their identity");

    const auto invalid = (out / L"InvalidPieces.shadowpet").wstring();
    for (const char *fields : {
        R"("setPieces":{})", R"("setPieces":null)", R"("setPieces":[])",
        R"("setPieces":{"feet":"cheer"})", R"("setPieces":{"head":42})",
        R"("setPieces":{"head":"CHEER"})", R"("setPieces":{"head":"unknown"})",
        R"("setPieces":{"head":"solo"})", R"("setPieces":{"detail":"cheer"})",
        R"("setPieces":{"head":null})", R"("setPieces":{"head":"cheer","clothes":"solo"})",
        R"("setPieces":{"head":"cheer"},"memeKey":"cheer")", R"("setPieces":{"head":"cheer"},"memeKey":null)",
        R"("setPieces":{"head":"cheer"},"useRegularReaction":"yes")"
    }) {
        std::string source = R"({"format":"shadow.pet","version":1,"template":"Shadow","name":"Pep","movement":"cat","finish":{"wear":0,"pattern":0,"charm":0,"fabric":15222864,)";
        source += fields;
        source += "}}";
        exchange::saveBytes(invalid, source.data(), source.size(), true);
        rejects([&] { exchange::read(invalid, SCSpeciesCat); }, "invalid slot combination accepted");
    }
    fs::remove(invalid);
    std::printf("PASS %d set file checks over %d exports, %d single pieces, 54 full looks, 14 rejected inputs\n", checks - before, files, singles);
}
