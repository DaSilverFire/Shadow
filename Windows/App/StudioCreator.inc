// Included after Studio::Coat. The only CPU paint cache belongs to the current
// fitted surface. A whole undo stack never retains GPU coats or whole meshes.
struct Studio::Fitting {
    uint64_t body = 0, topology = 0;
    BodyFit fit;
    vector<SCVertex> vertices, adjusted;
    PaintSurface layer{nullptr, sc_paint_free}, projected{nullptr, sc_paint_free};
    std::unique_ptr<SCMuzzle, decltype(&sc_muzzle_free)> muzzle{nullptr, sc_muzzle_free};
    int headSize = 0;
    std::array<float, 5> adjustment{};
    bool editing = false;

    SCPaintSurface *surface(const Cat &cat) {
        if (!layer)
            layer.reset(sc_paint_make(cat.model, vertices.data(), int(vertices.size())));
        return layer.get();
    }

    // Three older appearance presets deform the mesh in the vertex shader.
    // Mirror only those offsets on the picking copy. The brush still stores
    // addresses and replays its coverage on the original fitted topology.
    const SCVertex *placed(const Coat &coat, float nose) {
        const auto *s = coat.shape;
        if (s[0] == 0 && s[1] == 1 && s[2] == 0 && !nose) return vertices.data();
        const std::array<float, 5> key{s[0], s[1], s[2], nose, coat.kit.tipY};
        if (adjustment == key && !adjusted.empty()) return adjusted.data();
        adjustment = key;
        projected.reset();
        adjusted = vertices;
        const auto smooth = [](double a, double b, double x) {
            const auto t = std::clamp((x - a) / (b - a), 0., 1.);
            return t * t * (3. - 2. * t);
        };
        for (auto &v : adjusted) {
            const int k = v.bones[0];
            auto *p = v.position;
            if ((k >= 5 && k <= 16) || k >= 48) {
                p[0] *= s[1];
                if (nose > 0 && (k == 5 || (k >= 48 && k <= 50)))
                    p[1] -= float(nose * smooth(1.09, -coat.kit.tipY - .075, -p[1]) * (1 - smooth(1.396, 1.53, p[2])));
                if (s[0] > 0 && (k == 7 || k == 12)) {
                    const float ear = float(smooth(1.84, 2.3, p[2]) * v.weights[0] / 255.);
                    if (s[0] == 1) p[2] -= .17f * ear;
                    if (s[0] == 2) p[2] += .115f * ear;
                    if (s[0] == 3) {
                        p[0] += std::copysign(.139f * ear, p[0]);
                        p[2] -= .07f * ear;
                    }
                }
            } else if (s[2] && k >= 31 && k <= 42) {
                double t = -31;
                for (int j = 0; j < 4; ++j) t += v.bones[j] * v.weights[j] / 255.;
                const double a = s[2] == 1 ? -.027 : s[2] == 2 ? .098 * smooth(0, 5, t)
                                        : .016 + .077 * smooth(0, 4.9, t) * (1. - smooth(5.6, 11, t));
                const auto *n = v.normal;
                const double length = std::hypot(n[0], n[1], n[2]);
                if (length > 1.e-6)
                    for (int j = 0; j < 3; ++j) p[j] += float(n[j] * a / length);
            }
        }
        return adjusted.data();
    }
};
Studio::Fitting *Studio::fitting(const Cat &cat, const BodyFit &fit) {
    if (work && work->body == cat.body && work->fit == fit) return work.get();
    const auto mesh = sc_model_mesh(cat.model);
    auto next = std::make_unique<Fitting>();
    next->fit = fit;
    next->body = cat.body;
    next->topology = work && work->body == cat.body ? work->topology : sc_paint_topology(cat.model);
    const auto *v = fit.apply(cat.model, mesh, next->vertices);
    if (!v || !next->topology) return nullptr;
    if (v == mesh.vertices) next->vertices.assign(v, v + mesh.vertexCount);
    work = std::move(next);
    return work.get();
}
void Studio::releaseContact() { work.reset(); }

bool Studio::contact(const Cat &cat, const SCPortrait &p, bool paint, Contact &out) {
    out = {};
    if (cat.imported || !cat.model || !p.boneCount) return false;
    const auto *c = coat(cat);
    if (!c) return false;
    auto *f = fitting(cat, c->fitted);
    if (!f) return false;
    f->editing = true;
    out.topology = f->topology;
    out.pose = p;
    const float nose = c->pose(cat, out.pose, true, false);
    const auto *vertices = f->placed(*c, nose);
    const int count = int(f->vertices.size());
    if (!paint)
        return sc_creator_face_points(cat.model, vertices, count, &out.pose, &out.points) != 0;
    if (vertices == f->vertices.data()) {
        out.surface = f->surface(cat);
    } else {
        if (!f->projected) f->projected.reset(sc_paint_make(cat.model, vertices, count));
        out.surface = f->projected.get();
    }
    return out.surface != nullptr;
}

bool Studio::decorate(Coat &c, const Cat &cat, const Coat *prior) {
    c.design = cat.finish.creator;
    if (!c.design) return true;
    const auto &art = c.design.get();
    for (const auto &part : art.parts)
        if (!cat.finish.coversMount(part.mount)) c.visible.push_back(part);
    const auto upload = [&](Ref<ID3D11Buffer> &to, const void *bytes, size_t count, UINT flags) {
        const D3D11_BUFFER_DESC desc{UINT(count), D3D11_USAGE_IMMUTABLE, flags, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA from{bytes, 0, 0};
        return count && SUCCEEDED(d3d->CreateBuffer(&desc, &from, to.put()));
    };
    if (art.expressions.mesh()) {
        const auto sameMesh = [&](const SCFaceParts &p) {
            const auto &n = c.faceParts;
            return n.eyes == p.eyes && n.nose == p.nose && n.mouth == p.mouth && n.iris == p.iris &&
                   n.otherIris == p.otherIris && n.noseTint == p.noseTint && n.mouthTint == p.mouthTint;
        };
        if (prior && prior->faceCount && sameMesh(prior->faceParts)) {
            c.faceV = prior->faceV;
            c.faceI = prior->faceI;
            c.faceCount = prior->faceCount;
        } else {
            const auto mesh = sc_model_mesh(cat.model);
            vector<SCVertex> copy;
            const auto *rest = work && work->body == cat.body && work->fit == c.fitted
                                   ? work->vertices.data() : c.fitted.apply(cat.model, mesh, copy);
            SCMemeMesh shape{};
            std::unique_ptr<SCFaceKit, decltype(&sc_face_free)> kit(
                sc_face_make(cat.model, c.faceParts, rest, mesh.vertexCount, &shape), sc_face_free);
            if (!kit || !upload(c.faceV, shape.vertices, shape.vertexCount * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER) ||
                !upload(c.faceI, shape.indices, shape.indexCount * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER)) return false;
            c.faceCount = shape.indexCount;
        }
    }
    const bool samePaint = prior && prior->design->topology == art.topology && prior->design->dabs == art.dabs;
    if (!art.dabs.empty() && samePaint) {
        c.inkV = prior->inkV;
        c.jawInkV = prior->jawInkV;
        c.detail = prior->detail;
    } else if (!art.dabs.empty()) {
        auto *f = fitting(cat, c.fitted);
        if (!f) return false;
        // A replaced optional body must never acquire somebody else's pixels.
        // The saved source remains intact so restoring the body restores paint.
        if (art.topology == f->topology) {
            const int count = int(f->vertices.size());
            vector<uint8_t> rgba;
            if (!art.paint(f->surface(cat), rgba, count) ||
                !upload(c.inkV, rgba.data(), rgba.size(), D3D11_BIND_VERTEX_BUFFER)) return false;
            vector<uint8_t> detail(256 * 256 * 4);
            if (sc_paint_detail(f->surface(cat), detail.data(), int(detail.size()))) {
                D3D11_SUBRESOURCE_DATA data{detail.data(), 256 * 4, 0};
                const auto t = texture(d3d.get(), {256, 256}, DXGI_FORMAT_R8G8B8A8_UNORM, 1,
                                       D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE, &data);
                if (!t || FAILED(d3d->CreateShaderResourceView(t.get(), nullptr, c.detail.put()))) return false;
            }
            if (c.headCount) {
                if (!f->muzzle) {
                    SCMuzzleMesh head{};
                    f->muzzle.reset(sc_muzzle_make(cat.model, f->vertices.data(), count, &head));
                    if (!f->muzzle || head.headCount != int(c.headCount)) return false;
                    f->headSize = head.vertexCount;
                }
                vector<uint8_t> headInk(size_t(f->headSize) * 4);
                if (!sc_muzzle_paint(f->muzzle.get(), rgba.data(), count, headInk.data(), f->headSize) ||
                    !upload(c.jawInkV, headInk.data(), headInk.size(), D3D11_BIND_VERTEX_BUFFER)) return false;
            }
        }
    }
    if (!c.visible.empty() && prior && c.visible == prior->visible) {
        c.wearV = prior->wearV;
        c.wearI = prior->wearI;
        c.wearCount = prior->wearCount;
    } else if (!c.visible.empty()) {
        const auto mesh = sc_model_mesh(cat.model);
        vector<SCVertex> copy;
        const auto *rest = work && work->body == cat.body && work->fit == c.fitted
                               ? work->vertices.data() : c.fitted.apply(cat.model, mesh, copy);
        vector<SCWearPart> parts;
        for (const auto &p : c.visible) parts.push_back(p.native());
        SCMemeMesh kit{};
        std::unique_ptr<SCWearKit, decltype(&sc_wear_free)> keeper(
            sc_wear_make(cat.model, parts.data(), int(parts.size()), rest, mesh.vertexCount, &kit), sc_wear_free);
        if (!keeper || !upload(c.wearV, kit.vertices, kit.vertexCount * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER) ||
            !upload(c.wearI, kit.indices, kit.indexCount * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER)) return false;
        c.wearCount = kit.indexCount;
    }
    // Once the app has immutable GPU buffers, ordinary playback needs no
    // adjacency, picking maps, muzzle transfer table or full CPU layers.
    if (work && !work->editing) work.reset();
    return true;
}
