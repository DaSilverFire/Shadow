// Offline bridge. Use the very same surface colours and poses as the live app.
// The staging files are local to one build, not a second runtime asset format.
#include "Model.hpp"
#include "IdleVariations.hpp"
#include "Follow.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace fs = std::filesystem;

namespace {
void write(const fs::path &path, const void *data, size_t size) {
    std::ofstream file(path, std::ios::binary);
    file.write(static_cast<const char *>(data), std::streamsize(size));
    if (!file)
        throw std::runtime_error("Cannot write " + path.string());
}
// One surface for all visemes. The extra drawing joints are only used
// offline here to sculpt shape keys around the original Head and Jaw.
void jaw(const SCModel &model, const SCVertex *fitted, const fs::path &folder) {
    SCMuzzleMesh data{};
    const std::unique_ptr<SCMuzzle, decltype(&sc_muzzle_free)> owner(
        sc_muzzle_make(&model, fitted, model.mesh.vertexCount, &data), sc_muzzle_free);
    if (!owner)
        throw std::runtime_error("Cannot fit dog head");
    static_assert(sizeof(SCVertex) == 40, "Canine export layout");
    const auto count = size_t(data.vertexCount);
    write(folder / "head.vtx", data.vertices, count * sizeof(SCVertex));
    write(folder / "head.tri", data.indices, size_t(data.headCount+data.mouthCount)*sizeof(uint32_t));
    std::vector<float> surfaces;
    surfaces.reserve(25*count*3);
    const auto sculpt = [&](float jaw, float articulation) {
        SCPortrait p{};
        p.boneCount = 48;
        for (int i = 0; i < 48; ++i)
            p.skin[i][0] = p.skin[i][5] = p.skin[i][10] = 1.f;
        p.face = {0,0,.26f*jaw,jaw,articulation};
        sc_muzzle_pose(data.fit,&p);
        for (size_t j = 0; j < count; ++j) {
            const auto &v = data.vertices[j];
            for (int row = 0; row < 3; ++row) {
                double value = 0;
                for (int i = 0; i < 4; ++i) {
                    const auto *m = p.skin[v.bones[i]] + 4*row;
                    value += v.weights[i]*(m[0]*v.position[0]+m[1]*v.position[1]+m[2]*v.position[2]+m[3]);
                }
                surfaces.push_back(float(value/255.));
            }
        }
    };
    sculpt(.04f,0);
    for (float voice : {0.f,1.f,-1.f})
        for (int i = 1; i <= 8; ++i)
            sculpt(.04f + (.93f/8)*i, voice);
    write(folder / "head.f32",surfaces.data(),surfaces.size()*sizeof(float));
}
void save(const fs::path &file, const fs::path &destination, int index, bool extended) {
    auto m = SCModel::open(file.string().c_str());
    if (!m)
        throw std::runtime_error("Invalid source " + file.string());
    const bool native = m->speciesVersion || std::string(m->name) == "Moss" || std::string(m->name) == "Pesto" ||
                        std::string(m->name) == "Dahlia" || std::string(m->name) == "Toast" ||
                        std::string(m->name) == "Sola" || std::string(m->name) == "Lumi" || std::string(m->name) == "Leo";
    if (!extended && native) return; // retain the 3.6 export recipe
    const auto look = sc_look_info(index);
    const std::string key = index ? look.key : m->name;
    auto dir = destination / key;
    fs::create_directories(dir);
    const auto &mesh = m->mesh;
    std::ofstream metadata(dir / "model.txt");
    metadata << m->name << '\n'
             << (index ? look.title : m->name) << '\n'
             << m->dog << ' ' << index << ' ' << look.iris << ' ' << look.otherIris << '\n';
    std::vector<SCVertex> fresh;
    if (index) {
        fresh.resize(mesh.vertexCount);
        if (!sc_model_look(m.get(), index, -1, fresh.data(), mesh.vertexCount))
            throw std::runtime_error("Cannot resolve " + key);
        // Each fur part occupies a contiguous range in the project exporter.
        std::vector<float> fur;
        for (int i = 0; i < std::min(6, mesh.partCount); ++i) {
            const auto &part = mesh.parts[i];
            if (mesh.paints[part.paint].kind != SCPaintDyed)
                continue;
            const auto *start = mesh.indices + part.first;
            const auto range = std::minmax_element(start, start + part.count);
            const auto lower = *range.first, upper = *range.second;
            for (unsigned k = lower; k <= upper; ++k) {
                const auto &v = fresh[k];
                for (float f : mesh.vertices[k].position)
                    fur.push_back(f);
                for (float f : v.position)
                    fur.push_back(f);
                const auto rg = unsigned(v.uv[0]);
                for (auto c : {rg >> 8, rg & 255u, unsigned(v.uv[1])})
                    fur.push_back(float(c) / 255);
            }
        }
        write(dir / "fur.f32", fur.data(), fur.size() * sizeof(float));
    }
    if (m->dog)
        jaw(*m,index ? fresh.data() : mesh.vertices,dir);
    const char *cat[] = {"Wind-up sneeze", "Flycatcher", "Blow a kiss", "Spooky arch"};
    const char *dog[] = {"Double sneeze", "Air catch", "Puppy kisses", "Howl"};
    const auto action = [&](int code, const char *name, int clip = -1) {
        const bool spin = code == 301;
        const bool variation = code == 302;
        const int roam = code >= 201 && code < 300 ? code - 200 : 0;
        const double span = variation ? shadow::idle_act::duration(*m) : spin ? 3.25 : roam ? sc_roam_meme_seconds(roam) :
                            clip < 0 ? sc_flourish_seconds(code) : m->clips[clip].seconds;
        const int ticks = int(std::lround(60 * span));
        metadata << code << ' ' << ticks << ' ' << name << '\n';
        std::vector<float> values;
        std::vector<float> voice;
        // Leave the 43 pet joints intact. The five normally unused prop
        // rows travel with these shots so Blender can key each piece too.
        const bool costume = sc_meme_species(code) >= 0;
        SCMemeMesh gear{};
        if (costume) {
            const std::unique_ptr<SCMemeKit, decltype(&sc_meme_free)> owner(
                sc_meme_make(m.get(),code,index ? fresh.data() : mesh.vertices,mesh.vertexCount,&gear),
                sc_meme_free);
            if (!owner)
                throw std::runtime_error("Cannot fit stage prop");
            const auto prefix = dir / std::to_string(code);
            write(prefix.string()+".vtx",gear.vertices,sizeof(SCVertex)*gear.vertexCount);
            write(prefix.string()+".tri",gear.indices,sizeof(uint32_t)*gear.indexCount);
        }
        std::vector<float> bridge;
        const std::unique_ptr<SCCompanion, decltype(&sc_destroy)> runner(
            spin ? sc_create(47) : nullptr,sc_destroy);
        SCInput input{};
        if (spin) {
            sc_use_model(runner.get(),m.get());
            input.screen={0.,0.,1600.,1100.};
            input.pointer={640.,512.};
            input.scale=1;
            for(int j=0;j<70;++j) {
                input.now+=1./60.;
                sc_step(runner.get(),sc_defaults(),input);
            }
        }
        double initialYaw=0;
        for (int frame = 0; frame <= ticks; ++frame) {
            const double t = double(frame) / ticks;
            SCPortrait p{};
            if (spin) {
                input.now+=1./60.;
                if (frame==1) sc_loading(runner.get(),SCWaitLongDog);
                if (frame==143) sc_loading(runner.get(),SCWaitOff);
                sc_step(runner.get(),sc_defaults(),input);
                sc_portrait(runner.get(),&p);
                // In the app yaw belongs to the view. In a reusable take
                // the same spin travels with the rig, independent of camera.
                if (!frame) initialYaw=p.yaw;
                const double a=p.yaw-initialYaw;
                for (int j=0;j<p.boneCount;++j) for (int k=0;k<4;++k) {
                    const double x=p.skin[j][k],y=p.skin[j][k+4];
                    p.skin[j][k]=float(x*std::cos(a)-y*std::sin(a));
                    p.skin[j][k+4]=float(y*std::cos(a)+x*std::sin(a));
                }
            } else if (variation) {
                auto idle = m->at(SCIdle, .085+t*span/m->clips[SCIdle].seconds);
                shadow::idle_act::play(idle,*m,t,-1);
                shadow::Bones solved{};
                shadow::solve(m->rig,idle,solved);
                shadow::skin(m->rig,solved,p.skin);
                p.boneCount=m->rig.count;
                p.face.jaw=float(idle.jaw);
            } else if (roam)
                sc_model_roam_meme(m.get(), roam, t, -1, .085 + .9*t*span/m->clips[SCIdle].seconds, 0, 108, &p);
            else if (clip < 0)
                sc_model_flourish(m.get(), code, t, -1, .085 + t * span / 4., 0, 108, &p);
            else
                sc_model_portrait(m.get(), clip, t, 0, 108, &p);
            if (p.boneCount != 48)
                throw std::runtime_error("Unexpected rig");
            if (m->dog || native)
                voice.push_back(m->dog ? p.face.articulation : p.face.jaw);
            if (costume)
                bridge.push_back(sc_meme_pose(gear.fit,&p));
            for (int i = 0; i < p.boneCount; ++i)
                for (float v : p.skin[i])
                    values.push_back(v);
        }
        write(dir / (std::to_string(code) + ".f32"), values.data(), values.size() * sizeof(float));
        if (m->dog || native)
            write(dir / (std::to_string(code) + ".voice"), voice.data(), voice.size() * sizeof(float));
        if (code == SCFlourishSnoop) {
            bridge.push_back(gear.fit.tipY);
            write(dir / "bridge.f32",bridge.data(),bridge.size()*sizeof(float));
        }
    };
    // New puppets get every clip sampled from the finished actor, without
    // borrowing any of the old cat or dog Actions from the underlying rig.
    if (extended && native) {
        for (int slot = 0; slot < SCClipCount; ++slot) {
            auto label = std::to_string(slot + 1) + " · " + sc_model_clip(m.get(),slot).title;
            if (slot < 9) label = "0" + label;
            action(100 + slot, label.c_str(), slot);
        }
    }
    const char *fox[] = {"Brush wave", "Pounce twice", "Cheek press", "Snow dig",
                         "Sneeze", "Firefly leap", "Nose kiss", "Turn and yip"};
    const char *rabbit[] = {"Paw hello", "Binky hop", "Ear cuddle", "Burrow",
                            "Sniffle", "Butterfly tap", "Bunny kiss", "Ear salute"};
    const char *panda[] = {"Paw fan", "Branch hop", "Brush cuddle", "Leaf pat",
                           "Achoo", "Paws up", "Cheek kiss", "Tail parade"};
    const char *raccoon[] = {"Finger wave", "Skitter", "Nose rub", "Treasure hunt",
                             "Dust sneeze", "Star grab", "Send a kiss", "Lookout"};
    const char *otter[] = {"Paddle wave", "River leap", "Cheek pats", "Paddle",
                           "Sneeze", "Pebble catch", "Nose kiss", "Float pose"};
    const char *ferret[] = {"Paw hello", "Side hop", "Head rub", "Dig",
                            "Snuffle", "Quick grab", "Whisker kiss", "Lookout"};
    const bool wild = m->species != SCSpeciesCat && m->species != SCSpeciesDog;
    const char *grove[][8] = {
        {"Tail hello", "Branch leap", "Paw nibble", "Quick dig", "Chirp", "Acorn catch", "Cheek kiss", "Tail flag"},
        {"Gentle wave", "Side step", "Cheek lean", "Leaf dig", "Snuffle", "Berry catch", "Heart puff", "Plume pose"},
        {"Paw hello", "Scamper", "Cheek rub", "Dig", "Squeak", "Seed catch", "Kiss", "Pocket pose"},
        {"Paw hello", "Greeting hop", "Chin scritch", "Root about", "Sniff", "Carrot catch", "Little kiss", "Whistle"},
        {"Salute", "Long jump", "Pack greeting", "Snow dig", "Huff", "Air catch", "Nose kiss", "Moon pose"},
        {"Paw wave", "Bounce", "Bear hug", "Scoop", "Grumble", "Honey catch", "Big kiss", "Bear stand"},
    };
    static_assert(std::size(grove) == SCSpeciesCount-SCSpeciesSquirrel);
    const auto greetings = m->species>=SCSpeciesSquirrel ? grove[m->species-SCSpeciesSquirrel] :
                           m->species == SCSpeciesFox ? fox :
                           m->species == SCSpeciesOtter ? otter :
                           m->species == SCSpeciesFerret ? ferret :
                           m->species == SCSpeciesRedPanda ? panda :
                           m->species == SCSpeciesRaccoon ? raccoon : rabbit;
    if (extended) {
        action(SCFlourishPeek, m->species == SCSpeciesRedPanda ? "Peer out" :
                              m->species == SCSpeciesRaccoon ? "Peep through" : "Peek");
        action(SCFlourishHook, m->species == SCSpeciesRedPanda ? "Cling" :
                              m->species == SCSpeciesRaccoon ? "Snatch" : "Reach");
        const char *usual[] = {"High five", "Hop", m->dog ? "Tilt" : "Nuzzle", m->dog ? "Bow" : "Pounce"};
        for (int kind = SCFlourishWave; kind <= SCFlourishPlay; ++kind)
            action(kind, (wild ? greetings : usual)[kind - SCFlourishWave]);
    }
    for (int kind = SCFlourishSneeze; kind <= SCFlourishShow; ++kind) {
        const int slot = kind - SCFlourishSneeze;
        action(kind, wild ? greetings[4+slot] : (m->dog ? dog : cat)[slot]);
    }
    // The IDs above 100 are local to this exporter, never new clip slots.
    if (!native) {
        action(100+SCPurr, m->dog ? "Play bow" : "Purr and knead", SCPurr);
        action(100+SCIdle, "At rest", SCIdle);
        action(100+SCListen, "Listen", SCListen);
        action(100+SCRun, "Ears in flight", SCRun);
        action(100+SCSleep, "Dream flick", SCSleep);
    }
    if (m->species == SCSpeciesDog) {
        action(SCFlourishGeeble, "Space paddle");
        action(SCFlourishWow, "Much wow");
        action(SCFlourishFetch, "Keep away");
        action(SCFlourishSnoop, "Let me do it");
    } else if (m->species == SCSpeciesCat) {
        action(SCFlourishGnarp, "Alien chirp");
        action(SCFlourishKeys, "Piano solo");
        action(SCFlourishBanana, "Big tears");
        action(SCFlourishToast, "Toaster pop");
    }
    if (extended) {
        const char *acts[] = {
            "Drum solo", "Double take", "Tea break", "Squeaky bop",
            "Mic check", "Face first", "Sneaky selfie", "Hide and seek",
            "Butter flip", "Three bites", "Ta-da!", "Mochi bounce",
            "Snap and chew", "Bee surprise", "Sushi balance", "Firefly dance",
            "Peekaboo", "Cookie catch", "Bubble bath", "Clue hunt",
            "Happy Claps", "Power Howl", "Pebble Toss", "Spa Day", "War Dance", "Pretzel Mode",
            "Gravity Check", "Scratch Spot", "Brush Blanket", "Bunny Flop",
            "Tightrope", "Sleight of Paw", "Back Float", "Limbo",
            "Acorn Count", "Flag Tail", "Warning Stomp", "Plume Parade",
            "Pocket Picnic", "Wheel Sprint", "Popcorn", "Wheek Parade",
            "Moon Call", "Trail Scout", "Honey Dip", "Big Hug"
        };
        static_assert(sizeof(acts) / sizeof(*acts) == SCFlourishCount-SCFlourishBongo);
        for (int kind = SCFlourishBongo; kind < SCFlourishCount; ++kind)
            if (sc_meme_species(kind) == int(m->species)) action(kind, acts[kind-SCFlourishBongo]);
        // Separate IDs keep the original Actions and costume keys stable.
        for (int kind = 1; kind <= sc_roam_meme_count(); ++kind)
            if (sc_roam_meme_species(kind) == int(m->species)) {
                auto title = std::string("Free Roam | ") + sc_roam_meme_name(kind);
                action(200 + kind, title.c_str());
            }
        if (native) action(302,"Idle | A moment to myself");
        if (sc_wait_style(m.get(),SCWaitChase,0)==SCWaitLongDog)
            action(301,"Loading | Stretch and spin");
    }
    if (!metadata)
        throw std::runtime_error("Cannot write model metadata");
    std::cout << key << " on " << m->name << '\n';
}
} // namespace

int main(int argc, char **argv) {
    const bool extended = argc >= 4 && std::string(argv[3]) == "--families";
    if (argc != 3 && !extended) {
        std::cerr << "Usage: export Assets/Cats staging [--families [model or look keys...]]\n";
        return 1;
    }
    const fs::path cats = argv[1], destination = argv[2];
    const auto wanted = [&](const std::string &key) {
        return argc <= 4 || std::find(argv + 4, argv + argc, key) != argv + argc;
    };
    try {
        if (fs::exists(destination) && !fs::is_empty(destination))
            throw std::runtime_error("Use a fresh destination");
        for (const auto &file : fs::directory_iterator(cats))
            if (file.path().extension() == ".cat" && wanted(file.path().stem().string()))
                save(file.path(), destination, 0, extended);
        for (int i = 1; i <= sc_look_count(); ++i) {
            const auto f = cats / (std::string(sc_look_info(i).base) + ".cat");
            if (wanted(sc_look_info(i).key) && fs::is_regular_file(f))
                save(f, destination, i, extended);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
