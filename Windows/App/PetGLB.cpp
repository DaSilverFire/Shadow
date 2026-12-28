#include "MeshBuilder.hpp"
#include "PetJson.hpp"
#include <wincodec.h>
#include <bit>
#include <set>

namespace win::exchange {
namespace {
using UV = std::array<float, 2>;
uint32_t wordAt(const char *ptr) {
    uint32_t v;
    std::memcpy(&v, ptr, 4);
    return v;
}
struct Transform {
    Vec a{1, 0, 0}, b{0, 1, 0}, c{0, 0, 1}, t{};
    Vec linear(Vec v) const { return a * v.x + b * v.y + c * v.z; }
    Transform operator*(const Transform &rhs) const {
        return {linear(rhs.a), linear(rhs.b), linear(rhs.c), linear(rhs.t) + t};
    }
    float determinant() const { return a.dot(b.cross(c)); }
    Transform inverseTranspose(float d) const {
        return {b.cross(c) * (1 / d), c.cross(a) * (1 / d), a.cross(b) * (1 / d), {}};
    }
};
float scalar(const Json &v) {
    const float f = float(numberOf(v));
    require(std::isfinite(f));
    return f;
}
Vec triple(const Json &a, int i) { return {scalar(element(a, i)), scalar(element(a, i + 1)), scalar(element(a, i + 2))}; }
Transform local(const Json &node) {
    if (has(node, "matrix")) {
        const auto &m = list(node, "matrix");
        require(m.size() == 16);
        for (const auto &n : m)
            scalar(n);
        return {triple(m, 0), triple(m, 4), triple(m, 8), triple(m, 12)};
    }
    auto value = [&](const char *key, Vec fallback) {
        if (!has(node, key))
            return fallback;
        const auto &v = list(node, key);
        require(v.size() == 3);
        return triple(v, 0);
    };
    const Vec s = value("scale", {1, 1, 1});
    Transform m;
    if (has(node, "rotation")) {
        const auto &q = list(node, "rotation");
        require(q.size() == 4);
        Vec v = triple(q, 0);
        float w = scalar(q.at(3)), d = v.length2() + w * w;
        require(d >= .99f && d <= 1.01f);
        d = 1 / std::sqrt(d);
        v = v * d;
        w *= d;
        const auto [x, y, z] = v;
        m.a = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)};
        m.b = {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)};
        m.c = {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    }
    return {m.a * s.x, m.b * s.y, m.c * s.z, value("translation", {})};
}

// Use only the built-in PNG/JPEG decoders. No URI is resolved. Check
// dimensions before requesting pixels, then store portable premultiplied RGBA.
PetMesh::Image decodeImage(std::string_view data, bool png, size_t budget) {
    const std::string_view magic = png ? std::string_view("\x89PNG\r\n\x1a\n", 8) : std::string_view("\xff\xd8\xff", 3);
    require(data.starts_with(magic), texture);
    Ref<IWICImagingFactory> wic;
    Ref<IWICStream> stream;
    Ref<IWICBitmapDecoder> decoder;
    Ref<IWICBitmapFrameDecode> frame;
    Ref<IWICBitmapScaler> scale;
    Ref<IWICFormatConverter> rgba;
    const auto ok = [](HRESULT hr) { require(SUCCEEDED(hr), texture); };
    ok(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, wic.any()));
    ok(wic->CreateStream(stream.put()));
    ok(stream->InitializeFromMemory(reinterpret_cast<BYTE *>(const_cast<char *>(data.data())), DWORD(data.size())));
    ok(CoCreateInstance(png ? CLSID_WICPngDecoder : CLSID_WICJpegDecoder, nullptr, CLSCTX_INPROC_SERVER, IID_IWICBitmapDecoder, decoder.any()));
    ok(decoder->Initialize(stream.get(), WICDecodeMetadataCacheOnDemand));
    ok(decoder->GetFrame(0, frame.put()));
    UINT w = 0, h = 0;
    ok(frame->GetSize(&w, &h));
    require(w && h && std::max(w, h) <= 2048, texture);
    IWICBitmapSource *source = frame.get();
    if (std::max(w, h) > 1024) {
        const double k = 1024. / std::max(w, h);
        w = std::max(1u, UINT(std::lround(w * k)));
        h = std::max(1u, UINT(std::lround(h * k)));
        ok(wic->CreateBitmapScaler(scale.put()));
        ok(scale->Initialize(source, w, h, WICBitmapInterpolationModeFant));
        source = scale.get();
    }
    require(w * h <= budget, texture);
    ok(wic->CreateFormatConverter(rgba.put()));
    ok(rgba->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
    PetMesh::Image image{int(w), int(h), vector<uint8_t>(w * h * 4)};
    ok(rgba->CopyPixels(nullptr, w * 4, UINT(image.rgba.size()), image.rgba.data()));
    for (size_t i = 0; i < image.rgba.size(); i += 4)
        std::swap(image.rgba[i], image.rgba[i + 2]);
    return image;
}

struct Stream {
    const char *bytes;
    int rows, type, step, width;
    bool normalized;
    uint32_t raw(int i, int j = 0) const {
        uint32_t n = 0;
        std::memcpy(&n, bytes + size_t(i) * step + j * width, width);
        return n;
    }
    float get(int i, int j) const {
        const auto bits = raw(i, j);
        if (type == 5126)
            return std::bit_cast<float>(bits);
        return float(bits) / (normalized ? (width == 1 ? 255.f : 65535.f) : 1.f);
    }
    Vec vec(int i) const { return {get(i, 0), get(i, 1), get(i, 2)}; }
};
struct Reader {
    const Json &scene;
    std::string_view bin;
    MeshBuilder builder;
    std::set<int> visited;
    std::map<int, int> decoded;
    int primitives = 0, inputs = 0;
    size_t remaining = PetMesh::maxPixels;

    const Json &record(const char *collection, int id) const {
        return element(list(scene, collection), id);
    }
    struct View {
        std::string_view data;
        int stride;
    };
    View view(int id) const {
        const auto &v = record("bufferViews", id);
        const size_t start = field(v, "byteOffset", 0), n = integer(v.at("byteLength"));
        require(!integer(v.at("buffer")) && start <= bin.size() && n && n <= bin.size() - start);
        return {bin.substr(start, n), field(v, "byteStride", -1)};
    }
    Stream stream(int id, int lo, int hi, std::initializer_list<int> types, int count = 0) const {
        const auto &a = record("accessors", id);
        require(has(a, "bufferView") && !has(a, "sparse"), resources);
        const View v = view(integer(a.at("bufferView")));
        const string f = word(a.at("type"));
        const int cols = f == "SCALAR" ? 1 : f == "VEC2" ? 2 : f == "VEC3" ? 3 : f == "VEC4" ? 4 : 0;
        const int type = integer(a.at("componentType")), rows = integer(a.at("count"), PetMesh::maxIndices);
        require(cols >= lo && cols <= hi && rows && (!count || rows == count) && std::find(types.begin(), types.end(), type) != types.end());
        const int component = type == 5121 ? 1 : type == 5123 ? 2 : 4;
        const int width = cols * component, step = v.stride < 0 ? width : v.stride, offset = field(a, "byteOffset", 0);
        const int span = int(v.data.size());
        require(step >= width && step <= 252 && offset <= span - width && rows - 1 <= (span - width - offset) / step);
        return {v.data.data() + offset, rows, type, step, component, a.value("normalized", false)};
    }
    int raster(int index) {
        if (auto it = decoded.find(index); it != decoded.end())
            return it->second;
        const auto &image = record("images", index);
        const string mime = word(image.at("mimeType"));
        auto &images = builder.mesh.images;
        require(!has(image, "uri") && images.size() < 16 && (mime == "image/png" || mime == "image/jpeg"), texture);
        auto pixels = decodeImage(view(integer(image.at("bufferView"))).data, mime == "image/png", remaining);
        remaining -= size_t(pixels.width) * pixels.height;
        const int slot = int(images.size());
        images.push_back(std::move(pixels));
        return decoded[index] = slot;
    }

    static float srgb(float c) {
        return c <= .0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - .055f;
    }
    void append(const Json &p, const Transform &world, int part, const vector<int> &bones) {
        require(++primitives <= 128, large);
        const auto &attrs = p.at("attributes");
        require(field(p, "mode", 4) == 4 && has(attrs, "POSITION"), resources);
        const auto positions = stream(integer(attrs.at("POSITION")), 3, 3, {5126});
        const int count = positions.rows;
        auto &mesh = builder.mesh;
        require(size_t(count) <= PetMesh::maxVertices - mesh.vertices.size(), large);
        const auto attribute = [&](const char *name, int lo, int hi, std::initializer_list<int> allowed) -> std::optional<Stream> {
            if (!has(attrs, name))
                return {};
            return stream(integer(attrs.at(name)), lo, hi, allowed, count);
        };
        auto normal = attribute("NORMAL", 3, 3, {5126});
        auto color = attribute("COLOR_0", 3, 4, {5126, 5121, 5123});
        auto joints = attribute("JOINTS_0", 4, 4, {5121, 5123});
        auto weights = attribute("WEIGHTS_0", 4, 4, {5126, 5121, 5123});
        std::optional<Stream> uv;
        Vec tint{1, 1, 1};
        PetMesh::Section section{uint32_t(mesh.triangles.size()), 0};
        if (has(p, "material")) {
            const auto &mat = record("materials", integer(p.at("material")));
            if (has(mat, "pbrMetallicRoughness")) {
                const auto &pbr = mat.at("pbrMetallicRoughness");
                if (has(pbr, "baseColorFactor")) {
                    const auto &factor = list(pbr, "baseColorFactor");
                    require(factor.size() == 4);
                    for (const auto &f : factor) {
                        const float n = scalar(f);
                        require(n >= 0 && n <= 1);
                    }
                    tint = triple(factor, 0);
                }
                if (has(pbr, "baseColorTexture")) {
                    const auto &map = pbr.at("baseColorTexture");
                    const auto &tex = record("textures", integer(map.at("index")));
                    const string key = "TEXCOORD_" + std::to_string(field(map, "texCoord", 0));
                    uv = attribute(key.c_str(), 2, 2, {5126, 5121, 5123});
                    require(bool(uv) && has(tex, "source"), texture);
                    section.image = raster(integer(tex.at("source")));
                    if (has(tex, "sampler")) {
                        const auto &sampler = record("samplers", integer(tex.at("sampler")));
                        section.clampU = field(sampler, "wrapS", 0) == 33071;
                        section.clampV = field(sampler, "wrapT", 0) == 33071;
                    }
                }
            }
        }
        const float determinant = world.determinant();
        require(std::isfinite(determinant) && std::abs(determinant) > 1e-20f);
        const auto normals = world.inverseTranspose(determinant);
        const auto base = uint32_t(mesh.vertices.size());
        for (int i = 0; i < count; ++i) {
            vector<MeshBuilder::Influence> mix;
            if (joints && weights && !bones.empty())
                for (int k = 0; k < 4; ++k) {
                    const float v = weights->get(i, k);
                    require(v >= 0 && v <= 1.001f, rig);
                    if (!v)
                        continue;
                    const auto j = joints->raw(i, k);
                    require(j < bones.size(), rig);
                    if (bones[j] < 0) {
                        mix.clear();
                        break;
                    }
                    mix.emplace_back(bones[j], v);
                }
            const Vec rgb = color ? color->vec(i) * tint : tint;
            const auto texel = uv ? UV{uv->get(i, 0), uv->get(i, 1)} : UV{};
            builder.vertex(world.linear(positions.vec(i)) + world.t, normal ? normals.linear(normal->vec(i)) : Vec{},
                           {srgb(rgb.x), srgb(rgb.y), srgb(rgb.z)}, part, std::move(mix), texel);
        }
        std::optional<Stream> indices;
        if (has(p, "indices"))
            indices = stream(integer(p.at("indices")), 1, 1, {5121, 5123, 5125});
        const int n = indices ? indices->rows : count;
        inputs += n;
        require(inputs <= int(PetMesh::maxIndices) && n % 3 == 0, large);
        const auto slot = [&](int i) { return indices ? indices->raw(i) : uint32_t(i); };
        for (int i = 0; i < n; i += 3) {
            const auto a = slot(i), b = slot(i + 1), c = slot(i + 2);
            require(std::max({a, b, c}) < uint32_t(count));
            builder.triangle(base + a, base + (determinant < 0 ? c : b), base + (determinant < 0 ? b : c));
        }
        section.count = uint32_t(mesh.triangles.size()) - section.first;
        if (section.count)
            mesh.sections.push_back(section);
    }
    static int owner(const Json &j, int fallback) {
        const int id = has(j, "name") ? joint(word(j.at("name"), 4096)) : -1;
        return id >= 0 ? id : fallback;
    }
    void walk(int id, const Transform &parent = {}, int depth = 0, int part = -1) {
        require(depth < 64 && visited.insert(id).second);
        const auto &node = record("nodes", id);
        const auto world = parent * local(node);
        part = owner(node, part);
        if (has(node, "mesh")) {
            const auto &mesh = record("meshes", integer(node.at("mesh")));
            vector<int> bones;
            if (has(node, "skin")) {
                const auto &ids = list(record("skins", integer(node.at("skin"))), "joints");
                require(ids.size() <= 1024, rig);
                for (const auto &index : ids)
                    bones.push_back(owner(record("nodes", integer(index)), -1));
            }
            const int joint = owner(mesh, part);
            for (auto &primitive : list(mesh, "primitives"))
                append(primitive, world, joint, bones);
        }
        if (has(node, "children"))
            for (const auto &child : list(node, "children"))
                walk(integer(child), world, depth + 1, part);
    }
};

#include "GLBMotion.hpp"

MeshRef parseGlb(const std::string &bytes, Animations *clips, bool body) {
    const size_t length = bytes.size();
    const auto *p = bytes.data();
    require(length >= 28 && wordAt(p) == 0x46546c67 && wordAt(p + 4) == 2 && wordAt(p + 8) == length &&
            wordAt(p + 16) == 0x4e4f534a, format);
    const size_t n = wordAt(p + 12), bin = n + 20;
    require(n && n <= 4194304 && n % 4 == 0 && n <= length - 28 && wordAt(p + bin + 4) == 0x004e4942 &&
            wordAt(p + bin) == length - bin - 8, resources);
    const auto scene = parse({p + 20, n});
    const auto &buffers = list(scene, "buffers");
    const auto &nodes = list(scene, "nodes");
    require(scene.at("asset").at("version") == "2.0" && buffers.size() == 1 && !has(buffers.at(0), "uri") && nodes.size() <= 4096 &&
            (!has(scene, "extensionsRequired") || list(scene, "extensionsRequired").empty()), resources);
    if (has(scene, "images"))
        for (const auto &image : list(scene, "images"))
            require(!has(image, "uri"), resources);
    const size_t size = integer(buffers.at(0).at("byteLength"));
    require(size && size <= wordAt(p + bin) && wordAt(p + bin) - size < 4);
    Reader reader{scene, {p + bin + 8, size}};
    if (clips) *clips = readTracks(reader);
    if (!body) return {};
    if (has(scene, "scenes")) {
        const auto &visible = element(list(scene, "scenes"), field(scene, "scene", 0));
        if (has(visible, "nodes"))
            for (auto &root : list(visible, "nodes"))
                reader.walk(integer(root));
    } else {
        std::set<int> children;
        for (const auto &node : nodes)
            if (has(node, "children"))
                for (auto &child : list(node, "children"))
                    children.insert(integer(child));
        for (int i = 0; i < int(nodes.size()); ++i)
            if (!children.count(i))
                reader.walk(i);
    }
    if (clips && *clips && reader.builder.mesh.triangles.empty()) throw ClipOnly(*clips);
    return reader.builder.finish();
}
} // namespace
MeshRef readGlb(const std::string &bytes, Animations *clips) {
    return parseGlb(bytes, clips, true);
}
Animations glbClips(const std::string &bytes) {
    Animations clips;
    try { parseGlb(bytes, &clips, false); }
    catch (const Json::exception &) { throw std::runtime_error(badTrack); }
    return clips;
}
} // namespace win::exchange
