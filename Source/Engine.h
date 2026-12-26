#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace gdj
{
enum Group { gKick, gSnare, gToms, gHat, gCrash, gRide, gSplash, gChina, gRim, gPerc, numGroups };
inline const char* const groupNames[numGroups] = { "Kick","Snare","Toms","Hi-Hat","Crash","Ride","Splash","China","Rim Shot","Percussion" };

enum Pad { Kick, Snare, RimShot, Tom1, Tom2, FloorTom, HatClosed, HatPedal, HatOpen, Crash1, Crash2, Crash3,
           Ride, RideBell, Splash1, Splash2, Splash3, China, Claps, Percussion, ElectroPad, numPads };

struct PadInfo { const char* id; const char* name; Group group; int note; };
inline const PadInfo padInfo[numPads] = {
    {"Kick","Kick",gKick,36}, {"Snare","Snare",gSnare,38}, {"RimShot","Rim Shot",gRim,37},
    {"Tom1","Tom 1",gToms,48}, {"Tom2","Tom 2",gToms,45}, {"FloorTom","Floor Tom",gToms,43},
    {"HiHatClosed","Hi-Hat Closed",gHat,42}, {"HiHatPedal","Hi-Hat Pedal",gHat,44}, {"HiHatOpen","Hi-Hat Open",gHat,46},
    {"Crash1","Crash 1",gCrash,49}, {"Crash2","Crash 2",gCrash,57}, {"Crash3","Crash 3",gCrash,31},
    {"Ride","Ride",gRide,51}, {"RideBell","Ride Bell",gRide,53},
    {"Splash1","Splash 1",gSplash,55}, {"Splash2","Splash 2",gSplash,29}, {"Splash3","Splash 3",gSplash,30},
    {"China","China",gChina,52}, {"Claps","Claps",gPerc,39}, {"Percussion","Percussion",gPerc,54},
    {"Pad","Electronic Pad",gPerc,60} };

struct Sample
{
    juce::String name, source;          // source: "factory:ID" o ruta absoluta
    juce::AudioBuffer<float> audio;
    double rate = 48000.0;
};

struct Layer { std::shared_ptr<const Sample> sample; int lo = 1, hi = 127; };

struct PadParams { float gainDb, pan, tune, attackMs, releaseMs, start, end, sens; bool reverse; };

class Engine
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { const juce::SpinLock::ScopedLockType l (lock); for (auto& v : voices) v.layer.reset(); }

    // Hilo de mensajes
    bool addLayer (int pad, const juce::String& source, int lo = 1, int hi = 127, bool replace = false);
    void setRange (int pad, int index, int lo, int hi);
    void removeLayer (int pad, int index);
    void clearPad (int pad);
    std::vector<Layer> getLayers (int pad) const;

    // Hilo de audio
    void noteOn (int pad, float velocity, const PadParams&);
    void choke (int pad, float ms = 30.0f);
    void render (std::array<juce::AudioBuffer<float>, numPads>&, int numSamples);

private:
    struct Voice
    {
        std::shared_ptr<const Sample> layer;
        int pad = 0;
        double pos = 0, inc = 1, first = 0, last = 0;
        float gainL = 0, gainR = 0, env = 0, attackStep = 1, releaseStep = 0.001f;
        bool releasing = false;
        juce::uint32 age = 0;
    };

    void publish (int pad, std::vector<Layer>);
    std::array<std::vector<Layer>, numPads> pads;
    std::array<int, numPads> roundRobin {};
    std::array<Voice, 96> voices;
    std::vector<std::shared_ptr<const Sample>> retired;  // nunca se libera memoria en el hilo de audio
    mutable juce::SpinLock lock;
    double sr = 48000.0;
    juce::uint32 counter = 0;
};
}
