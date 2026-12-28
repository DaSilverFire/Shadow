// Included inside PetGLB.cpp so motion and geometry use exactly the same
// checked accessors, views, transforms and named joints.
constexpr char badTrack[] = "This GLB animation has invalid tracks or timing.";
enum class Property { Rotate, Move, Scale };
enum class Sampling { Linear, Step, Cubic };
struct Quat {
    Vec v;
    float w = 0;
    Quat operator+(Quat b) const { return {v + b.v, w + b.w}; }
    Quat operator-(Quat b) const { return {v - b.v, w - b.w}; }
    Quat operator*(float x) const { return {v * x, w * x}; }
    float dot(Quat q) const { return v.dot(q.v) + w * q.w; }
    Quat unit() const {
        const float n = dot(*this);
        require(n > 1e-10f && std::isfinite(n), badTrack);
        return *this * (1 / std::sqrt(n));
    }
    Quat delta(Quat rest) const {
        // q * inverse(rest), normalized.
        return Quat{v * rest.w - rest.v * w - v.cross(rest.v), dot(rest)}.unit();
    }
};
int boneID(string label) {
    if (label.size() > 256)
        return -1;
    if (int id = joint(label); id >= 0)
        return id;
    label = label.substr(label.rfind(':') + 1);
    std::erase_if(label, [](unsigned char c) { return !std::isalpha(c); });
    for (auto &c : label)
        c = char(std::tolower((unsigned char)c));
    static const std::map<string, int> aliases{
        {"hips", 1},           {"hip", 1},           {"body", 0},         {"armature", 0},
        {"leftear", 7},        {"earleft", 7},       {"earl", 7},         {"rightear", 12},
        {"earright", 12},      {"earr", 12},         {"leftpaw", 19},     {"leftfrontpaw", 19},
        {"pawl", 19},          {"lefthand", 19},     {"handl", 19},       {"rightpaw", 22},
        {"rightfrontpaw", 22}, {"pawr", 22},         {"righthand", 22},   {"handr", 22},
        {"leftfoot", 26},      {"footl", 26},        {"lefthindpaw", 26}, {"rightfoot", 30},
        {"footr", 30},         {"righthindpaw", 30}, {"tail", 31},        {"tailbase", 31},
        {"tailtip", 42},       {"head", 5},          {"jaw", 6},          {"neck", 4},
        {"chest", 3},          {"spine", 2}};
    auto it = aliases.find(label);
    return it == aliases.end() ? -1 : it->second;
}

struct Track {
    int bone;
    Property property;
    Sampling mode;
    Quat rest;
    Transform parent, basis;
    vector<float> times;
    vector<Quat> samples;
    Quat sample(float t) const {
        size_t end = std::upper_bound(times.begin(), times.end(), t) - times.begin();
        const auto a = end ? end - 1 : 0, b = std::min(end, times.size() - 1);
        const bool cubic = mode == Sampling::Cubic;
        const auto v = samples[cubic ? 3 * a + 1 : a];
        if (a == b || mode == Sampling::Step)
            return v;
        const float span = times[b] - times[a], u = (t - times[a]) / span;
        if (cubic) {
            const auto w = samples[3 * b + 1];
            const auto slope = samples[3 * a + 2] * (1 - u) - samples[3 * b] * u;
            const auto q = v + (w - v) * (u * u * (3 - 2 * u)) + slope * (span * u * (1 - u));
            require(std::isfinite(q.dot(q)), badTrack);
            return property == Property::Rotate ? q.unit() : q;
        }
        auto w = samples[b];
        if (property != Property::Rotate)
            return v + (w - v) * u;
        float d = v.dot(w);
        if (d < 0)
            w = w * -1, d = -d;
        if (d >= .9995f)
            return (v + (w - v) * u).unit();
        const float angle = std::acos(d);
        return (v * std::sin((1 - u) * angle) + w * std::sin(u * angle)) * (1 / std::sin(angle));
    }
    void apply(float t, PetKey &key) const {
        const auto v = sample(t);
        const auto add = [&](int id, float value) { key.value[id] += value; };
        const bool left = bone == 7 || (bone >= 17 && bone <= 19) || (bone >= 23 && bone <= 26);
        const float sign = left ? 1.f : -1.f;
        if (property == Property::Scale) {
            if (bone == 6)
                add(SCMotionJaw, (v.v.y - rest.v.y) * 1.5f);
            if (bone <= 3 && std::abs(rest.v.y) > .00001f)
                add(SCMotionSquash, (1 - v.v.y / rest.v.y) / .16f);
            return;
        }
        if (property == Property::Move) {
            auto d = parent.linear(v.v - rest.v);
            switch (bone) {
            case 0:
                add(SCMotionHop, std::max(0.f, d.y) / .47f);
                add(SCMotionSquash, -std::min(0.f, d.y) / .15f);
                add(SCMotionSway, d.x / .34f);
                break;
            case 1:
            case 2:
            case 3:
                add(SCMotionSway, d.x / .22f);
                add(SCMotionRise, d.y / .22f);
                break;
            case 4:
            case 5:
                add(SCMotionBow, -d.y / .25f);
                add(SCMotionSway, d.x / .25f);
                break;
            case 6:
                add(SCMotionJaw, -d.y / .13f);
                break;
            case 19:
            case 22:
                add(left ? SCMotionPawL : SCMotionPawR, d.y / .66f);
                add(left ? SCMotionReachL : SCMotionReachR, d.z / .39f);
                break;
            case 26:
            case 30:
                add(left ? SCMotionFootL : SCMotionFootR, d.y / .39f);
                break;
            case 11:
            case 16:
                add(SCMotionBlink, -d.y / .2f);
                break;
            case 9:
            case 14:
                add(SCMotionGazeX, d.x / .16f);
                add(SCMotionGazeY, d.y / .16f);
                break;
            }
            return;
        }
        const auto q = v.delta(rest);
        const float length = std::sqrt(q.v.length2());
        if (length < 1e-7f)
            return;
        const float angle = 2 * std::atan2(length, std::abs(q.w)) * 180 / float(pi);
        const auto d = basis.linear(q.v * ((q.w < 0 ? -angle : angle) / length));
        const float pitch = d.x, cant = -d.z, yaw = d.y;
        switch (bone) {
        case 4:
        case 5:
            add(SCMotionNod, pitch / 29);
            add(SCMotionTilt, cant / 31);
            add(SCMotionLook, yaw / 44);
            break;
        case 7:
        case 12:
            add(left ? SCMotionEarL : SCMotionEarR, (-pitch + sign * (cant - yaw) * .52f) / 54);
            break;
        case 8:
        case 9:
        case 13:
        case 14:
            add(SCMotionGazeX, yaw / 50);
            add(SCMotionGazeY, -pitch / 46);
            break;
        case 11:
        case 16:
            add(SCMotionBlink, std::abs(pitch) / 65);
            break;
        case 6:
            add(SCMotionJaw, std::abs(pitch) / 30);
            break;
        case 0:
        case 1:
            add(SCMotionRoll, cant / 14);
            add(SCMotionPitch, pitch / 13);
            add(SCMotionTwist, yaw / 37);
            break;
        case 2:
        case 3:
            add(SCMotionBow, pitch / 24);
            add(SCMotionSway, cant / 26);
            add(SCMotionTwist, yaw / 42);
            break;
        default:
            if (bone >= 17 && bone <= 22) {
                add(left ? SCMotionPawL : SCMotionPawR, (-pitch + sign * cant * .36f) / 56);
                add(left ? SCMotionReachL : SCMotionReachR, sign * yaw / 64);
            } else if (bone >= 23 && bone <= 30)
                add(left ? SCMotionFootL : SCMotionFootR, pitch / 52);
            else if (bone >= 31) {
                add(SCMotionTail, yaw / 48);
                add(bone < 34 ? SCMotionRaise : SCMotionCurl, pitch / (bone < 34 ? 32.f : 54.f));
            }
        }
    }
};

// Preserve endpoints and extrema in baked clips while keeping the timeline editable.
vector<PetKey> simplify(const vector<PetKey> &frames) {
    if (frames.size() <= 3)
        return frames;
    vector<PetKey> result{frames.front()};
    std::function<void(size_t, size_t)> split = [&](size_t a, size_t b) {
        size_t pick = 0;
        double worst = .0065;
        for (size_t i = a + 1; i < b; ++i) {
            const auto u = (frames[i].at - frames[a].at) / (frames[b].at - frames[a].at);
            for (int j = 0; j < SCMotionChannelCount; ++j) {
                const double diff =
                    std::abs(frames[i].value[j] - mix(frames[a].value[j], frames[b].value[j], u));
                if (diff > worst)
                    pick = i, worst = diff;
            }
        }
        if (!pick)
            return;
        split(a, pick);
        result.push_back(frames[pick]);
        split(pick, b);
    };
    split(0, frames.size() - 1);
    result.push_back(frames.back());
    return result;
}
std::optional<PetAction> convertTracks(const vector<Track> &tracks, wstring name, int number,
                                       size_t limit) {
    if (tracks.empty())
        return {};
    float first = tracks.front().times.front(), last = first;
    bool steps = true, fill = false;
    std::set<float> knots;
    for (auto &track : tracks) {
        first = std::min(first, track.times.front());
        last = std::max(last, track.times.back());
        if (knots.size() <= limit)
            knots.insert(track.times.begin(), track.times.end());
        steps &= track.mode == Sampling::Step;
        fill |= track.mode == Sampling::Cubic || track.property == Property::Rotate;
    }
    if (!(last > first))
        return {};
    const float span = last - first;
    require(span >= .001f && span <= 3600, badTrack);
    if (!steps && fill) {
        const int n = std::min(int(limit) - 1, std::max(2, int(std::ceil(span * 30))));
        for (int i = 0; i <= n; ++i)
            knots.insert(first + span * (float(i) / n));
    }
    vector<double> phases{0};
    if (knots.size() > limit) {
        for (size_t i = 1; i + 1 < limit; ++i)
            phases.push_back(double(i) / (limit - 1));
    } else {
        for (auto t : knots) {
            const double u = (t - first) / span;
            if (u - phases.back() > .0002 && u < .9998)
                phases.push_back(u);
        }
    }
    phases.push_back(1);
    bool changed = false;
    vector<PetKey> frames;
    for (double u : phases) {
        PetKey pose{u};
        pose.curve = steps ? 2 : 1;
        for (auto &track : tracks)
            track.apply(u == 1 ? last : first + float(u) * span, pose);
        for (int lane = 0; lane < SCMotionChannelCount; lane++) {
            const auto value = pose.value[lane];
            require(std::isfinite(value), badTrack);
            pose.set(lane, std::clamp(std::round(value * 10000) / 10000., -1., 1.));
        }
        changed |= pose.present != 0;
        frames.push_back(pose);
    }
    if (!changed)
        return {};
    for (auto &c : name)
        if (std::iswcntrl(c))
            c = L' ';
    name = name.substr(name.rfind(L'|') + 1);
    name.erase(0, name.find_first_not_of(L" \t\n\r"));
    name.erase(name.find_last_not_of(L" \t\n\r") + 1);
    size_t length = 0;
    for (int i = 0; i < 46 && length < name.size(); i++) {
        const wchar_t c = name[length++];
        if (c >= 0xd800 && c <= 0xdbff && length < name.size())
            ++length;
    }
    name.resize(length);
    if (name.empty())
        name = L"Take " + std::to_wstring(number);
    return PetAction{name, matchedClip(narrow(name)), steps ? frames : simplify(frames)};
}

Animations readTracks(const Reader &file) {
    const auto &scene = file.scene;
    if (!has(scene, "animations"))
        return {};
    const auto &takes = list(scene, "animations"), &nodes = list(scene, "nodes");
    require(takes.size() <= 64, large);
    vector<int> parents(nodes.size(), -1);
    for (int i = 0; i < int(nodes.size()); ++i)
        if (has(nodes[i], "children"))
            for (auto &ref : list(nodes[i], "children")) {
                const auto id = integer(ref);
                require(size_t(id) < nodes.size() && parents[id] < 0, badTrack);
                parents[id] = i;
            }
    std::map<int, Transform> matrices;
    std::function<Transform(int, int)> world = [&](int id, int depth) -> Transform {
        if (id < 0)
            return {};
        if (auto it = matrices.find(id); it != matrices.end())
            return it->second;
        require(depth <= 64, badTrack);
        return matrices[id] = world(parents[id], depth + 1) * local(nodes[id]);
    };
    int budget = 750000, number = 0;
    ActionList out;
    std::set<int> used;
    for (auto &take : takes) {
        ++number;
        const auto &channels = list(take, "channels"), &samplers = list(take, "samplers");
        require(channels.size() <= 1024 && samplers.size() <= 1024, large);
        std::set<std::pair<int, string>> targets;
        vector<Track> tracks;
        for (const auto &c : channels) {
            const auto &target = c.at("target");
            const auto path = word(target.at("path"));
            if (!has(target, "node") || (path != "rotation" && path != "translation" && path != "scale"))
                continue;
            const auto id = integer(target.at("node"));
            const auto &node = element(nodes, id);
            const int bone = has(node, "name") ? boneID(node.at("name").get<string>()) : -1;
            if (bone < 0)
                continue;
            require(!has(node, "matrix") && targets.emplace(id, path).second, badTrack);
            const auto &source = element(samplers, integer(c.at("sampler")));
            const auto mode = source.value("interpolation", "LINEAR");
            require(mode == "LINEAR" || mode == "STEP" || mode == "CUBICSPLINE", badTrack);
            Track track{bone,
                        path == "rotation" ? Property::Rotate
                        : path == "scale"  ? Property::Scale
                                           : Property::Move,
                        mode == "LINEAR" ? Sampling::Linear
                        : mode == "STEP" ? Sampling::Step
                                         : Sampling::Cubic};
            const int width = path == "rotation" ? 4 : 3;
            const auto in = file.stream(integer(source.at("input")), 1, 1, {5126});
            require(in.rows <= 40000 && !in.normalized, large);
            const auto values = file.stream(integer(source.at("output")), width, width, {5126},
                                            in.rows * (mode == "CUBICSPLINE" ? 3 : 1));
            require(values.rows <= budget && !values.normalized, large);
            budget -= values.rows;
            for (int i = 0; i < in.rows; ++i) {
                const float time = in.get(i, 0);
                require(time >= 0 && time <= 86400 && (!i || time > track.times.back()), badTrack);
                track.times.push_back(time);
            }
            for (int i = 0; i < values.rows; ++i) {
                Quat v{values.vec(i), width == 4 ? values.get(i, 3) : 0};
                const float n = v.dot(v);
                require(n < 1e14f, badTrack);
                if (width == 4 && (mode != "CUBICSPLINE" || i % 3 == 1)) {
                    require(n >= .98f && n <= 1.02f, badTrack);
                    v = v.unit();
                }
                track.samples.push_back(v);
            }
            (void)local(node);
            if (has(node, path.c_str())) {
                const auto &v = node.at(path);
                track.rest = {triple(v, 0), width == 4 ? scalar(v.at(3)) : 0};
            } else if (width == 4)
                track.rest.w = 1;
            else if (path == "scale")
                track.rest.v = {1, 1, 1};
            const auto m = world(parents[id], 0);
            const auto unit = [](Vec v) {
                require(v.length2() > 0 && std::isfinite(v.length2()), badTrack);
                return v * (1 / std::sqrt(v.length2()));
            };
            const auto x = unit(m.a), z = unit(x.cross(m.b)), y = z.cross(x);
            require(std::abs(m.determinant()) > 1e-12f && y.length2() >= .99f && y.length2() <= 1.01f,
                    badTrack);
            track.parent = m;
            track.basis = {x, y, z, {}};
            tracks.push_back(std::move(track));
        }
        const wstring label = has(take, "name") ? wide(take.at("name").get<string>().c_str()) : L"";
        if (auto action =
                convertTracks(tracks, label, number, std::min<size_t>(181, 4096 / takes.size()))) {
            if (action->clip >= 0 && !used.insert(action->clip).second)
                action->clip = -1;
            out.push_back(std::move(*action));
        }
    }
    return checkedActions(std::move(out));
}
