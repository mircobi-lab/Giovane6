// MBStudio91 Giovane6 - synth polifonico a un oscillatore per voce sul modello dei polifonici Roland del 1982.
// Motore scritto da zero, senza JUCE: DCO, HPF, VCF a 4 poli, VCA, un ADSR, LFO con ritardo, chorus, arpeggio.
#pragma once
#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace giovane6
{
struct Params
{
    // ARPEGGIO
    bool arpOn = false; int arpMode = 0; int arpRange = 1; float arpRate = 0.5f; bool arpSync = false; int arpDiv = 5; bool hold = false;
    // LFO
    float lfoRate = 0.4f, lfoDelay = 0.f; bool lfoAuto = true;
    // DCO
    float dcoLfo = 0.f, pwm = 0.f; int pwmMode = 0; bool pulse = false, saw = true; float sub = 0.f, noise = 0.f; int range = 1;
    // HPF
    float hpf = 0.f;
    // VCF
    float cutoff = 0.7f, res = 0.f, envAmt = 0.f, vcfLfo = 0.f, kybd = 0.f; bool envInvert = false;
    // VCA
    bool vcaGate = false; float vcaLevel = 0.8f;
    // ENV
    float attack = 0.f, decay = 0.4f, sustain = 1.f, release = 0.2f;
    // CHORUS
    int chorus = 1; float chorusNoise = 0.1f;
    // controlli e aggiunte
    float bendDco = 0.15f, bendVcf = 0.f; int octave = 0; float volume = 0.8f;
    float velVcf = 0.f, velVca = 0.f, analog = 0.3f, modWheelDepth = 0.5f;
    int voices = 6;
    double bpm = 120;
};

class Synth
{
public:
    static constexpr int maxVoices = 12;
    void prepare (double sampleRate);
    void setParams (const Params& p) { prm = p; }
    void noteOn (int note, int velocity);
    void noteOff (int note);
    void sustain (bool down);
    void pitchBend (float v) { bend = v; }          // -1..1
    void modWheel (float v) { wheel = v; }          // 0..1
    void lfoTrigger() { lfoManual = true; }          // tasto LFO TRIGGER nel modo MAN
    void panic();
    void render (float* left, float* right, int n);  // stereo
    int activeVoices() const;
    float lfoValue() const { return lfoOut; }
    std::array<bool, maxVoices> voiceOn() const;

private:
    struct Voice
    {
        int note = -1; bool gate = false; float vel = 1;
        double phase = 0, subPhase = 0; float inc = 0;
        float env = 0; int envStage = 0;              // 0 fermo, 1 attacco, 2 decadimento/sostegno, 3 rilascio
        float gateEnv = 0;
        std::array<float, 4> s {};                     // stadi del filtro
        float hpS = 0;
        float drift = 0, driftTarget = 0, cutSpread = 0;
        uint32_t age = 0;
        float pwSmooth = 0.5f;
    };
    void startVoice (int note, int vel);
    void releaseVoice (int note);
    void arpStep();
    float renderVoice (Voice&, float lfo, float noise);

    Params prm;
    double sr = 48000;
    std::array<Voice, maxVoices> v;
    uint32_t counter = 0;
    float bend = 0, wheel = 0;
    bool sustainDown = false;
    std::vector<int> held, sustained;               // tasti premuti e tenuti dal pedale
    // LFO
    double lfoPhase = 0; float lfoOut = 0, lfoFade = 0; bool lfoManual = false; int keysDown = 0;
    // ARPEGGIO
    std::vector<int> arpNotes; int arpIndex = -1, arpDir = 1, arpPlaying = -1; double arpClock = 0;
    // CHORUS
    std::vector<float> dl; int dlPos = 0; double chPhase1 = 0, chPhase2 = 0; float bbdL = 0, bbdR = 0, bbd2L = 0, bbd2R = 0;
    std::minstd_rand rng { 6 };
    std::uniform_real_distribution<float> uni { -1.f, 1.f };
};
}
