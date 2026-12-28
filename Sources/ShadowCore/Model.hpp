#pragma once
// One cat, as packed by Art/Pipeline/live.py: his shape, bones, paint and movements.
#include "Pose.hpp"
#include "ShadowCore.h"
#include <memory>
#include <vector>

struct SCModel {
    struct Clip {
        double seconds = 0;
        int frames = 0, first = 0;
        bool loops = false;
        double stride = 0; // floor covered in one cycle, for a gait
        const char *title = nullptr;
    };
    std::vector<uint8_t> file; // empty if it lies somewhere else
    const uint8_t *data = nullptr;
    size_t size = 0;
    char name[33] = {};
    bool dog = false; // canine rig, including foxes
    SCSpecies species = SCSpeciesCat;
    bool speciesVersion = false; // fitted to the second generation of rig shapes
    shadow::Skeleton rig;
    std::array<Clip, SCClipCount> clips{};
    const float *tracks = nullptr;
    const int16_t *purr = nullptr;
    int samples = 0;
    SCMesh mesh{};
    int tailLength = 0; // last joint carrying fur, even on a bobtail with all twelve bones
    double earDrop = 0, earFold = 0; // measured from the weighted tips, in the rest pose
    double earCrown = 0;

    // Worked out from the movements themselves, so another cat can differ.
    shadow::Pose standing;
    double riseAt = .36;                               // how far through waking he is on his feet
    std::array<std::array<double, 4>, 2> strideMiddle; // walk and run, along his body

    struct Motions {
        std::array<std::vector<SCMotionKey>, SCClipCount> frames;
        double upper[2]{}, lower[2]{};
        void apply(shadow::Pose &,int slot,double phase,bool looping) const;
    };
    std::unique_ptr<const Motions> edits;
    shadow::Pose at(int clip, double phase, bool edited = true) const;
    static std::unique_ptr<SCModel> open(const char *path);
    static std::unique_ptr<SCModel> load(const void *file, uint64_t size);

  private:
    bool parse();
    void study();
};
