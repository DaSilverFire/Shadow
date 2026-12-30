#pragma once
#include "CreatorDesign.hpp"
#include "PetJson.hpp"
#include "ExpressionCodec.hpp"
#include <charconv>

// Only included by PetFiles.cpp. Import, preferences and the local drawer all
// use this same validator. There are no resource paths in a creator design.
namespace win::exchange {
namespace {
constexpr char badCreator[] = "Check the face controls, paint layers and accessory parts in this design.";
constexpr char wrongBody[] =
    "This paint belongs to a different version of the pet. Use the original model to open it. Your file is unchanged.";
constexpr char badPaint[] = "The paint contains a point outside this pet's coat. Your file is unchanged.";
constexpr char badDetail[] = "Check the eye, ear, fur and accessory details in this version 4 pet.";

// Read and write from the same table so each optional field has just one
// spelling. Zero means neutral except for the three RGB fields.
struct DetailField {
    const char *name;
    int CreatorDetail::*field;
};
constexpr DetailField detailFields[]{
    {"eyeL", &CreatorDetail::eyeL}, {"eyeR", &CreatorDetail::eyeR}, {"pupil", &CreatorDetail::pupil},
    {"brow", &CreatorDetail::brow}, {"lash", &CreatorDetail::lash}, {"browColor", &CreatorDetail::browColor},
    {"earL", &CreatorDetail::earL}, {"earR", &CreatorDetail::earR},
    {"lengthL", &CreatorDetail::lengthL}, {"lengthR", &CreatorDetail::lengthR},
    {"tiltL", &CreatorDetail::tiltL}, {"tiltR", &CreatorDetail::tiltR},
    {"fur", &CreatorDetail::fur}, {"earTufts", &CreatorDetail::earTufts},
    {"cheekTufts", &CreatorDetail::cheekTufts}, {"mane", &CreatorDetail::mane},
    {"hair", &CreatorDetail::hair}, {"furColor", &CreatorDetail::furColor},
    {"hairColor", &CreatorDetail::hairColor}, {"bounce", &CreatorDetail::bounce}};

CreatorDetail detailFrom(const Json &j) {
    require(j.is_object() && !j.empty(), badDetail);
    CreatorDetail d;
    size_t recognized = 0;
    for (const auto &[name, field] : detailFields) {
        if (!j.contains(name)) continue;
        ++recognized;
        const bool color = d.*field == -1;
        d.*field = expressionNumber(j, name, color ? 0 : -100, color ? 0xffffff : 100);
    }
    if (j.contains("decals")) {
        ++recognized;
        const auto &marks = list(j, "decals");
        require(!marks.empty() && marks.size() <= SCDecalLimit, badDetail);
        for (const auto &m : marks) {
            require(m.is_object() && m.size() == 6, badDetail);
            d.decals.push_back({expressionNumber(m, "mount", SCWearHat, SCWearBackpack),
                                expressionNumber(m, "shape", 0, 3), expressionNumber(m, "x", -100, 100),
                                expressionNumber(m, "y", -100, 100), expressionNumber(m, "size", 20, 160),
                                expressionNumber(m, "color", 0, 0xffffff)});
        }
    }
    require(recognized == j.size() && !d.empty() && d.valid(), badDetail);
    return d;
}

Json detailJSON(const CreatorDetail &d) {
    Json j = Json::object();
    const CreatorDetail defaults;
    for (const auto &[name, field] : detailFields)
        if (d.*field != defaults.*field) j[name] = d.*field;
    for (const auto &m : d.decals)
        j["decals"].push_back({{"mount", m.mount}, {"shape", m.shape}, {"x", m.x}, {"y", m.y},
                               {"size", m.size}, {"color", m.color}});
    return j;
}

CreatorRef creatorFrom(const Json &j) {
    require(j.is_object(), badCreator);
    CreatorDesign d;
    if (j.contains("detail")) d.detail = detailFrom(j.at("detail"));
    if (j.contains("expressions")) d.expressions = expressionsFrom(j.at("expressions"));
    const auto whole = [](const Json &obj, const char *name) {
        const double n = numberOf(obj.at(name));
        require(n >= INT_MIN && n <= INT_MAX && n == std::floor(n), badCreator);
        return int(n);
    };
    if (has(j, "face")) {
        const auto &f = j.at("face");
        require(f.is_object(), badCreator);
        for (int i = 0; i < FacePlan::Count; ++i)
            d.face[i] = whole(f, FacePlan::keys[i]);
    }
    if (has(j, "parts")) {
        const auto &parts = list(j, "parts");
        require(parts.size() <= SCWearLimit, badCreator);
        for (const auto &p : parts) {
            require(p.is_object(), badCreator);
            d.parts.push_back({whole(p, "mount"), whole(p, "shape"), whole(p, "color"),
                               whole(p, "x"), whole(p, "y"), whole(p, "depth"), whole(p, "size"), whole(p, "tilt")});
        }
    }
    if (has(j, "dabs")) {
        const auto &paint = list(j, "dabs");
        require(paint.size() <= CreatorDesign::markLimit, badCreator);
        d.dabs.reserve(paint.size());
        for (const auto &m : paint) {
            require(m.is_object() && m.at("mirror").is_boolean() && m.at("erase").is_boolean(), badCreator);
            BrushMark b;
            b.triangle = whole(m, "triangle");
            b.u = numberOf(m.at("u"));
            b.v = numberOf(m.at("v"));
            b.radius = numberOf(m.at("radius"));
            b.softness = numberOf(m.at("softness"));
            b.opacity = numberOf(m.at("opacity"));
            b.angle = numberOf(m.at("angle"));
            b.color = whole(m, "color");
            b.shape = whole(m, "shape");
            b.layer = whole(m, "layer");
            b.mirror = m.at("mirror").get<bool>();
            b.erase = m.at("erase").get<bool>();
            d.dabs.push_back(b);
        }
    }
    require(has(j, "topology") == !d.dabs.empty(), badCreator);
    if (!d.dabs.empty()) {
        const auto key = word(j.at("topology"), 16);
        require(key.size() == 16 && key.find_first_not_of("0123456789abcdef") == std::string::npos, badCreator);
        const auto end = key.data() + key.size();
        const auto result = std::from_chars(key.data(), end, d.topology, 16);
        require(result.ec == std::errc{} && result.ptr == end && d.topology, badCreator);
    }
    require(d.valid() && !d.empty(), badCreator);
    return CreatorRef(std::move(d));
}

Json creatorJSON(const CreatorDesign &d) {
    require(d.valid() && !d.empty(), badCreator);
    Json j = Json::object();
    if (!d.detail.empty()) j["detail"] = detailJSON(d.detail);
    if (!d.expressions.empty()) j["expressions"] = expressionsJSON(d.expressions);
    if (!d.face.empty())
        for (int i = 0; i < FacePlan::Count; ++i)
            j["face"][FacePlan::keys[i]] = d.face[i];
    for (const auto &p : d.parts)
        j["parts"].push_back({{"mount", p.mount}, {"shape", p.shape}, {"color", p.color},
                              {"x", p.x}, {"y", p.y}, {"depth", p.depth}, {"size", p.size}, {"tilt", p.tilt}});
    if (!d.dabs.empty()) {
        char key[17];
        std::snprintf(key, sizeof key, "%016llx", static_cast<unsigned long long>(d.topology));
        j["topology"] = key;
        for (const auto &m : d.dabs)
            j["dabs"].push_back({{"triangle", m.triangle}, {"u", m.u}, {"v", m.v},
                                 {"radius", m.radius}, {"softness", m.softness}, {"opacity", m.opacity},
                                 {"angle", m.angle}, {"color", m.color}, {"shape", m.shape},
                                 {"mirror", m.mirror}, {"erase", m.erase}, {"layer", m.layer}});
    }
    return j;
}

// Delay checking surface addresses until the *selected* template is loaded.
// An offline import may be resumed after fetching the optional model.
void validatePaint(const CreatorDesign &d, const SCModel *model) {
    if (d.dabs.empty()) return;
    require(d.matches(model), wrongBody);
    const auto mesh = sc_model_mesh(model);
    for (const auto &m : d.dabs)
        require(m.triangle >= 0 && m.triangle < mesh.indexCount / 3, badPaint);
    PaintSurface surface(sc_paint_make(model, nullptr, 0), sc_paint_free);
    require(bool(surface), badPaint);
    for (const auto &m : d.dabs)
        require(sc_paint_accepts(surface.get(), m.hit()), badPaint);
}
} // namespace
std::string encodeCreator(const CreatorDesign &d) { return creatorJSON(d).dump(); }
CreatorRef decodeCreator(const std::string &text) { return creatorFrom(parse(text)); }
} // namespace win::exchange
