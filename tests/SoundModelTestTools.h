#pragma once
// Made-up models that use every table of SoundModelZone. tests/data/soundmodel/
// CyDawReference.inc holds what CyDaw's player gives for them.
#include <array>
#include <cmath>
#include <cydsp/synthesis/SoundModel.h>
#include <vector>
namespace soundmodeltest {
using cydsp::SoundModelZone;
struct Note {
    int model;
    double note, velocity, sampleRate, pitchRatio;
    cydsp::SoundModelSettings settings;
};
inline constexpr std::size_t referenceFrames = 40000, referenceRelease = 20000,
                             referenceStep = 1251;
// A decaying note of `partials`, `frames` long, with two bands of noise.
inline SoundModelZone note(int root, float velocity, int frames, int partials) {
    SoundModelZone z;
    z.rootNote = root;
    z.f0 = float(440 * std::exp2((root - 69) / 12.));
    z.velocity = velocity;
    z.frames = frames;
    z.inharmonicity = 2e-4f;
    z.harmonicCount = partials;
    z.bandCount = 2;
    z.noiseEdges = {200, 1500, 9000};
    for (int i = 0; i < frames; ++i) {
        for (int k = 1; k <= partials; ++k)
            z.harmonics.push_back(float(.25 * velocity / k * std::exp(-i * .004 * k)));
        z.noise.push_back(float(4e-8 * std::exp(-i * .02)));
        z.noise.push_back(float(1e-8 * std::exp(-i * .05)));
        z.pitchCents.push_back(float(12 * std::sin(i * .3)));
    }
    return z;
}
inline void addSides(SoundModelZone& z) {
    z.stereoFrames = {0, z.frames / 2, z.frames - 1};
    for (int row = 0; row < 3; ++row) {
        for (int k = 0; k < z.harmonicCount; ++k) {
            const auto left = float(1 + .3 * std::cos(k + row));
            z.partialLeft.push_back(left);
            z.partialRight.push_back(std::sqrt(2 - left * left));
        }
        for (int band = 0; band < z.bandCount; ++band) {
            z.noiseLeft.push_back(float(1 + .2 * band - .1 * row));
            z.noiseRight.push_back(2 - z.noiseLeft.back());
        }
    }
    for (int k = 0; k < z.harmonicCount; ++k) {
        z.phaseCos.push_back(float(std::cos(.4 * k)));
        z.phaseSin.push_back(float(std::sin(.4 * k)));
    }
    z.noiseCoherence = {.9f, .3f};
}
inline void addHead(SoundModelZone& z, int length) {
    for (int i = 0; i < length; ++i) {
        z.headLeft.push_back(float(.2 * std::sin(i * .017) * std::exp(-i / 2500.)));
        z.headRight.push_back(float(.15 * std::sin(i * .017 + .3) * std::exp(-i / 2500.)));
    }
    z.headRate = 44100;
    z.headFade = 600;
    for (int k = 0; k < z.harmonicCount; ++k)
        z.headPhase.push_back(float(.35 * k));
}
inline void addString(SoundModelZone& z) {
    auto& s = z.string;
    s.gain = .996f;
    s.pole = .3f;
    s.zero = .1f;
    s.order = 2;
    s.dispersion = -.4f;
    s.stages = 3;
    s.dips = {{420, 2, -1}, {1900, 3, -.5f}};
    for (int k = 1; k <= 30; ++k)
        s.excitationDb.push_back(float(-16 - 20 * std::log10(double(k))));
    s.bodyEdges = {80, 300, 900, 3000, 12000};
    s.bodyDb = {2, -1, 0, -4};
}
// 0: two pitches and two velocities, a head, sides, a loop, free ratios. 1: a string.
inline std::vector<SoundModelZone> model(int which) {
    std::vector<SoundModelZone> zones;
    if (which == 0) {
        zones.push_back(note(48, .4f, 120, 24));
        zones.push_back(note(48, .9f, 150, 32));
        zones.push_back(note(60, .7f, 100, 20));
        addSides(zones[1]);
        addHead(zones[1], 3000);
        zones[1].onset = .02f;
        auto& bell = zones[2];
        for (int k = 1; k <= 20; ++k)
            bell.ratios.push_back(float(k * (1 + .013 * k)));
        bell.loopStart = 20;
        bell.loopEnd = 45;
        bell.release = 60;
        for (int i = 0; i < 300; ++i)
            bell.attack.push_back(float(.1 * std::cos(i * .4) * std::exp(-i / 60.)));
        // Every fifth row kept.
        auto kept = bell;
        kept.harmonics.clear();
        kept.noise.clear();
        kept.pitchCents.clear();
        for (int frame = 0; frame < bell.frames; ++frame) {
            if (frame % 5 && frame != bell.frames - 1)
                continue;
            kept.keyFrames.push_back(frame);
            const auto row = std::size_t(frame);
            for (std::size_t k = 0; k < 20; ++k)
                kept.harmonics.push_back(bell.harmonics[row * 20 + k]);
            for (std::size_t band = 0; band < 2; ++band)
                kept.noise.push_back(bell.noise[row * 2 + band]);
            kept.pitchCents.push_back(bell.pitchCents[row]);
        }
        zones[2] = kept;
    } else {
        zones.push_back(note(52, .7f, 200, 30));
        addSides(zones[0]);
        addString(zones[0]);
    }
    return zones;
}
inline std::array<Note, 5> referenceNotes() {
    cydsp::SoundModelSettings moved;
    moved.harmonics = .8f;
    moved.noise = 1.5f;
    moved.attack = 1.2f;
    moved.brightness = 3;
    moved.formant = .7f;
    moved.inharmonicity = 1.6f;
    moved.pitchCurve = .5f;
    moved.speed = 1.4f;
    moved.releaseSeconds = .25f;
    moved.noisePitch = .6f;
    moved.attackPitch = .4f;
    moved.velocityDb = 15;
    moved.velocityBrightness = -5;
    return {{{0, 48, .9, 48000, 1, {}},
             {0, 54.3, .6, 48000, 1, {}},
             {0, 63, .7, 44100, 1.02, moved},
             {1, 52, .7, 48000, 1, {}},
             {1, 45.5, .3, 96000, 1, moved}}};
}
} // namespace soundmodeltest
