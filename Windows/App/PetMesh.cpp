#include "MeshBuilder.hpp"
#include <charconv>
#include <sstream>
#include <tuple>

namespace win {
using exchange::Vec;
using exchange::require;
void PetMesh::validate() {
    using namespace exchange;
    require(vertices.size() >= 3 && triangles.size() >= 3, empty);
    require(vertices.size() <= maxVertices && triangles.size() <= maxIndices, large);
    require(triangles.size() % 3 == 0);
    named = true;
    for (const auto &v : vertices) {
        const Vec p = point(v);
        const float norm = Vec{v.normal[0], v.normal[1], v.normal[2]}.length2();
        int sum = 0;
        for (int i = 0; i < 4; ++i) {
            require(v.bones[i] < 43);
            sum += v.weights[i];
        }
        require(p.valid() && norm >= .97f && norm <= 1.03f && (sum == 0 || sum == 255));
        require(v.uv[0] >= 0 && v.uv[0] <= 65535 && v.uv[1] >= 0 && v.uv[1] <= 255);
        named &= sum && p.z >= -.125f && p.z <= 2.98f && p.x * p.x + p.y * p.y <= 2.34f * 2.34f;
    }
    for (auto i : triangles)
        require(i < vertices.size());
    bool visible = false;
    for (size_t i = 0; i < triangles.size() && !visible; i += 3) {
        const auto a = point(vertices[triangles[i]]);
        visible = (point(vertices[triangles[i + 1]]) - a).cross(point(vertices[triangles[i + 2]]) - a).length2() > 1e-30f;
    }
    require(visible, empty);
    if (images.empty() && sections.empty() && uv.empty())
        return;
    require(images.size() <= 16 && sections.size() <= 128 && uv.size() == vertices.size(), texture);
    size_t pixels = 0, end = 0;
    for (auto &map : images) {
        require(map.width > 0 && map.width <= 1024 && map.height > 0 && map.height <= 1024, texture);
        size_t count = size_t(map.width) * map.height;
        pixels += count;
        require(pixels <= maxPixels && count * 4 == map.rgba.size(), texture);
    }
    for (auto &s : sections) {
        require(s.first == end && s.count && s.count % 3 == 0 && s.count <= triangles.size() - end &&
                (s.image == -1 || size_t(s.image) < images.size()), texture);
        end += s.count;
    }
    require(end == triangles.size(), texture);
    for (auto pair : uv)
        for (auto n : pair)
            require(std::abs(n) <= 100000, texture);
}

BoundMesh::BoundMesh(const MeshRef &raw, const ModelFit &rules, SCModel *guide) : source(raw), fit(rules), vertices(raw->vertices) {
    require(fit.valid() && (fit.mode != SCBindNamed || raw->named), exchange::rig);
    if (fit.zUp)
        for (auto &v : vertices)
            for (auto *p : {v.position, v.normal}) {
                std::swap(p[1], p[2]);
                p[2] = -p[2];
            }
    require(sc_model_fit(guide, vertices.data(), int(vertices.size()), raw->triangles.data(), int(raw->triangles.size()),
                         fit.mode, fit.turns, fit.scale) != 0, exchange::rig);
    for (const auto &v : vertices)
        for (int i = 0; i < 4; ++i)
            if (v.weights[i])
                tail = std::max(tail, int(v.bones[i]) - 30);
}
} // namespace win

namespace win::exchange {
int joint(std::string name) {
    if (name.empty() || name.size() > 256)
        return -1;
    static constexpr const char *keys[] = {
        "root", "pelvis", "spine", "chest", "neck", "head", "jaw",
        "ear.l", "eye.l", "gaze.l", "swirl.l", "lid.l", "ear.r", "eye.r", "gaze.r", "swirl.r", "lid.r",
        "arm.l", "forearm.l", "hand.l", "arm.r", "forearm.r", "hand.r",
        "thigh.l", "shin.l", "hock.l", "foot.l", "thigh.r", "shin.r", "hock.r", "foot.r",
        "tail.01", "tail.02", "tail.03", "tail.04", "tail.05", "tail.06",
        "tail.07", "tail.08", "tail.09", "tail.10", "tail.11", "tail.12"};
    name = name.substr(0, name.find(':'));
    for (auto &ch : name)
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
    auto it = std::find(std::begin(keys), std::end(keys), name);
    return it == std::end(keys) ? -1 : int(it - keys);
}

uint32_t MeshBuilder::vertex(Vec pos, Vec normal, Vec color, int owner, vector<Influence> weights, std::array<float, 2> coords) {
    require(mesh.vertices.size() < PetMesh::maxVertices, large);
    require(pos.valid() && color.finite());
    SCVertex v{};
    pos.toShadow().into(v.position);
    const auto byte = [](float v) { return std::round(std::clamp(v, 0.f, 1.f) * 255); };
    v.uv[0] = byte(color.x) * 256 + byte(color.y);
    v.uv[1] = byte(color.z);
    if (!weights.empty()) {
        require(weights.size() <= 4, rig);
        std::stable_sort(weights.begin(), weights.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        float total = 0;
        for (auto [bone, weight] : weights) {
            require(bone >= 0 && bone < 43 && weight >= 0, rig);
            total += weight;
        }
        require(std::isfinite(total) && total > 0, rig);
        int remain = 255;
        for (int j = int(weights.size()) - 1; j >= 0; --j) {
            v.bones[j] = uint8_t(weights[j].first);
            v.weights[j] = uint8_t(j ? std::min(remain, int(std::round(weights[j].second / total * 255))) : remain);
            remain -= v.weights[j];
        }
    } else if (owner >= 0) {
        require(owner < 43, rig);
        v.bones[0] = uint8_t(owner);
        v.weights[0] = 255;
    }
    const float length = std::sqrt(normal.length2());
    const bool use = std::isfinite(length) && length > 1e-10f;
    if (use)
        (normal.toShadow() * (1 / length)).into(v.normal);
    normals.emplace_back();
    authored.push_back(use);
    mesh.uv.push_back(coords);
    mesh.vertices.push_back(v);
    return uint32_t(mesh.vertices.size() - 1);
}

void MeshBuilder::triangle(uint32_t a, uint32_t b, uint32_t c) {
    require(mesh.triangles.size() + 3 <= PetMesh::maxIndices, large);
    require(std::max({a, b, c}) < mesh.vertices.size());
    const Vec base = point(mesh.vertices[a]);
    const auto n = (point(mesh.vertices[b]) - base).cross(point(mesh.vertices[c]) - base);
    if (n.length2() <= 1e-30f)
        return;
    for (auto i : {a, b, c}) {
        mesh.triangles.push_back(i);
        if (!authored[i])
            normals[i] = normals[i] + n;
    }
}

MeshRef MeshBuilder::finish() {
    vector<uint32_t> remap(mesh.vertices.size(), UINT32_MAX);
    auto out = std::make_shared<PetMesh>();
    out->vertices.reserve(mesh.vertices.size());
    for (auto &i : mesh.triangles) {
        auto &j = remap[i];
        if (j == UINT32_MAX) {
            SCVertex v = mesh.vertices[i];
            if (!authored[i]) {
                const float len = std::sqrt(normals[i].length2());
                require(std::isfinite(len) && len > 1e-13f);
                (normals[i] * (1 / len)).into(v.normal);
            }
            j = uint32_t(out->vertices.size());
            out->vertices.push_back(v);
            if (!mesh.images.empty())
                out->uv.push_back(mesh.uv[i]);
        }
        i = j;
    }
    if (!mesh.images.empty()) {
        out->sections = std::move(mesh.sections);
        out->images = std::move(mesh.images);
    }
    out->triangles = std::move(mesh.triangles);
    out->validate();
    return out;
}

namespace {
int objIndex(std::string_view token, size_t count) {
    int value = 0;
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, value);
    require(result.ec == std::errc{} && result.ptr == end && value && value >= -int(count) && value <= int(count));
    return value > 0 ? value - 1 : int(count) + value;
}
Vec triple(std::istringstream &line) {
    Vec v;
    require(bool(line >> v.x >> v.y >> v.z) && v.finite());
    return v;
}
} // namespace

MeshRef readObj(const std::string &data) {
    require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data.data(), int(data.size()), nullptr, 0) > 0, format);
    using Key = std::tuple<int, int, int, unsigned>;
    std::map<Key, uint32_t> stored;
    vector<Vec> normals, points;
    vector<std::optional<Vec>> colors;
    vector<vector<int>> owners;
    int object = -1, group = -1;
    unsigned pigment = 0xd3a273;
    MeshBuilder b;
    std::istringstream source(data);
    for (std::string line; std::getline(source, line);) {
        require(line.size() <= 65536, large);
        std::istringstream fields(line.substr(0, line.find('#')));
        fields.imbue(std::locale::classic());
        std::string op;
        if (!(fields >> op))
            continue;
        if (op == "v") {
            require(points.size() < PetMesh::maxVertices, large);
            points.push_back(triple(fields));
            Vec rgb;
            if (fields >> rgb.x >> rgb.y >> rgb.z) {
                require(rgb.finite());
                colors.emplace_back(std::max({rgb.x, rgb.y, rgb.z}) > 1 ? rgb * (1.f / 255) : rgb);
            } else
                colors.emplace_back();
            owners.emplace_back();
        } else if (op == "vn") {
            require(normals.size() < PetMesh::maxIndices, large);
            normals.push_back(triple(fields));
        } else if (op == "o" || op == "g") {
            std::string name;
            fields >> name;
            if (op == "o") {
                object = joint(name);
                group = -1;
            } else
                group = joint(name);
        } else if (op == "usemtl") {
            std::string name;
            fields >> name;
            name = name.substr(name.rfind('_') + 1);
            const auto end = name.data() + name.size();
            const auto parsed = std::from_chars(name.data(), end, pigment, 16);
            if (name.size() != 6 || parsed.ec != std::errc{} || parsed.ptr != end)
                pigment = 0xd3a273;
        } else if (op == "f") {
            int n = 0;
            uint32_t start = 0, prev = 0;
            for (std::string field; fields >> field;) {
                require(n < 4096);
                std::string_view item(field);
                const auto slash = item.find('/');
                const int v = objIndex(item.substr(0, slash), points.size());
                const auto second = slash == item.npos ? item.npos : item.find('/', slash + 1);
                require(second == item.npos || item.find('/', second + 1) == item.npos);
                const int normal = second != item.npos && second + 1 < item.size() ? objIndex(item.substr(second + 1), normals.size()) : -1;
                const int j = group >= 0 ? group : object;
                if (j >= 0) {
                    auto &used = owners[v];
                    if (used.size() < 4 && std::find(used.begin(), used.end(), j) == used.end())
                        used.push_back(j);
                }
                auto [it, add] = stored.try_emplace({v, normal, j, pigment}, 0);
                if (add) {
                    const Vec c{float(pigment >> 16), float((pigment >> 8) & 255), float(pigment & 255)};
                    it->second = b.vertex(points[v], normal >= 0 ? normals[normal] : Vec{}, colors[v].value_or(c * (1.f / 255)), j);
                }
                const auto id = it->second;
                if (!n)
                    start = id;
                if (n > 1)
                    b.triangle(start, prev, id);
                ++n;
                prev = id;
            }
            require(n >= 3);
        }
        // An OBJ never asks Windows to resolve a material library, texture, or script.
    }
    for (const auto &[key, i] : stored) {
        const auto &bones = owners[std::get<0>(key)];
        if (std::get<2>(key) < 0 || bones.size() < 2)
            continue;
        for (size_t k = 0; k < bones.size(); ++k) {
            b.mesh.vertices[i].bones[k] = uint8_t(bones[k]);
            b.mesh.vertices[i].weights[k] = uint8_t(255 / bones.size() + (k < 255 % bones.size()));
        }
    }
    return b.finish();
}
} // namespace win::exchange
