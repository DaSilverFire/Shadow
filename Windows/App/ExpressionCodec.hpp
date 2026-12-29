#pragma once
// This codec is used both for .shadowpet import and isolated local storage.
// A feature's hidden frames survive switching from a drawing to a 3D part.
#include "Expressions.hpp"
#include "PetJson.hpp"
namespace win::exchange {
namespace {
constexpr auto badFace = "Check the facial features, drawings and frame timings in this pet.";
int expressionNumber(const Json &j, const char *key, int low, int high) {
    const double n = numberOf(j.at(key));
    require(n >= low && n <= high && n == std::floor(n), badFace);
    return int(n);
}
FaceArt expressionsFrom(const Json &j) {
    require(j.is_object() && !j.empty(), badFace);
    FaceArt art;
    size_t total = 0;
    for (int i = 0; i < FaceArt::Colors; ++i)
        if (has(j, FaceArt::colors[i])) art.tints[i] = expressionNumber(j, FaceArt::colors[i], 0, 0xffffff);
    for (int i = 0; i < FaceArt::Count; ++i) {
        const auto key = FaceArt::styles[i];
        if (has(j, key)) art.style[i] = expressionNumber(j, key, -1, 3);
        const auto frames = FaceArt::timelines[i];
        if (!has(j, frames)) continue;
        const auto &seq = list(j, frames);
        require(!seq.empty() && seq.size() <= FaceArt::frameLimit, badFace);
        for (const auto &f : seq) {
            require(f.is_object(), badFace);
            FaceFrame frame;
            frame.ticks = expressionNumber(f, "ticks", 1, 100);
            frame.track = expressionNumber(f, "track", SCExpressionSleep, SCClipCount - 1);
            const auto &lines = list(f, "strokes");
            require(lines.size() <= FaceFrame::lineLimit, badFace);
            FaceFrame::Lines ink;
            ink.reserve(lines.size());
            size_t count = 0;
            for (const auto &line : lines) {
                require(line.is_object() && line.at("erase").is_boolean(), badFace);
                InkLine stroke;
                stroke.color = expressionNumber(line, "color", 0, 0xffffff);
                stroke.width = numberOf(line.at("width"));
                stroke.opacity = numberOf(line.at("opacity"));
                stroke.erase = line.at("erase").get<bool>();
                const auto &points = list(line, "points");
                count += points.size();
                total += points.size();
                require(!points.empty() && count <= FaceFrame::pointLimit && total <= FaceArt::totalLimit, badFace);
                stroke.points.reserve(points.size());
                for (const auto &p : points) {
                    require(p.is_object(), badFace);
                    stroke.points.push_back({numberOf(p.at("x")), numberOf(p.at("y"))});
                }
                require(stroke.valid(), badFace);
                ink.push_back(std::move(stroke));
            }
            frame.replace(std::move(ink));
            art.frames[i].push_back(std::move(frame));
        }
    }
    require(art.valid() && !art.empty(), badFace);
    return art;
}
Json expressionsJSON(const FaceArt &art) {
    require(art.valid() && !art.empty(), badFace);
    Json j = Json::object();
    for (int i = 0; i < FaceArt::Colors; ++i)
        if (art.tints[i]) j[FaceArt::colors[i]] = *art.tints[i];
    for (int i = 0; i < FaceArt::Count; ++i) {
        if (art.style[i]) j[FaceArt::styles[i]] = *art.style[i];
        for (const auto &f : art.frames[i]) {
            Json frame = {{"track", f.track}, {"ticks", f.ticks}, {"strokes", Json::array()}};
            for (const auto &l : f.lines()) {
                Json line = {{"color", l.color}, {"width", l.width}, {"opacity", l.opacity}, {"erase", l.erase},
                             {"points", Json::array()}};
                auto &points = line["points"];
                points.get_ref<Json::array_t &>().reserve(l.points.size());
                for (const auto &p : l.points)
                    points.push_back({{"x", p.x}, {"y", p.y}});
                frame["strokes"].push_back(std::move(line));
            }
            j[FaceArt::timelines[i]].push_back(std::move(frame));
        }
    }
    return j;
}
} // namespace
} // namespace win::exchange
