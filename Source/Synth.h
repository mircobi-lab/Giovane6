// MBStudio91 Giovane6 - synth polifonico a un oscillatore per voce sul modello dei polifonici Roland del 1982.
// Motore scritto da zero, senza JUCE: DCO, HPF, VCF a 4 poli, VCA, un ADSR, LFO con ritardo, chorus, arpeggio.
// Due caratteri: DCO 82 (quello di partenza) e VCO P8, sul modello dei polifonici Korg del 1981 e del POLYEIGHT:
// VCO con deriva, filtro a 4 celle saturanti tipo 2044, effetti BBD chorus, phase ed ensemble.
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
    // CARATTERE P8 e aggiunte: con questi valori il suono resta quello della versione 0.1
    int model = 0;                                  // 0 DCO 82, 1 VCO P8
    int voiceMode = 0; float detune = 0.25f;        // 0 POLY, 1 DOUBLE (due voci per nota), 2 UNISON
    float glide = 0.f;                              // 0..1 = 0..5 secondi
    int subOct = 0;                                 // 0 = un'ottava sotto, 1 = due ottave sotto
    int lfoWave = 0;                                // TRI, SAW, RAMPA, QUADRA, SENO, S&H
    float lfoVca = 0.f;                             // tremolo
    bool pwmFree = false; float pwmRate = 0.5f;     // PWM con un suo generatore
    int fx = 0; float fxAmount = 0.5f, fxWidth = 0.5f;   // 0 spento, 1 chorus, 2 phase, 3 ensemble
    float touchVcf = 0.f;                           // aftertouch sul filtro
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
    void pressure (float v) { for (auto& x : this->v) x.touch = v; channelTouch = v; }          // aftertouch di canale
    void polyPressure (int note, float v) { for (auto& x : this->v) if (x.note == note) x.touch = v; }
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
        // carattere P8 e modi delle voci
        int layer = 0; float detune = 0, glideOff = 0, glideStep = 0, lastNote = -1;
        float touch = 0, touchSm = 0, wander = 0, wanderTarget = 0, tuneOff = 0, curve = 0, pwOff = 0, envScale = 1;
        float inPrev = 0; double subPhase4 = 0;
    };
    void startVoice (int note, int vel, int layer = 0);
    void trigger (int note, int vel);               // POLY, DOUBLE o UNISON
    void stealGlide (Voice&, int newNote);
    void releaseVoice (int note);
    void arpStep();
    float renderVoice (Voice&, float lfo, float noise);
    float filterP8 (Voice&, float in, float fc, float res);
    void effectsP8 (float mono, float& l, float& r);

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
    // P8: PWM autonomo, S&H, ultima nota per il glide, tre linee BBD
    double pwmPhase = 0; float pwmOut = 0, shValue = 0, channelTouch = 0; int lastNote = -1;
    struct Bbd { std::vector<float> buf; int pos = 0; std::array<float, 4> f {}; float delay = 0; };
    std::array<Bbd, 3> bbd; double fxPhase = 0, fxPhase2 = 0; float fxFeedback = 0, fxMix = 0;
    std::minstd_rand rng2 { 1981 };                 // separato: il carattere 82 usa sempre la stessa sequenza
    float rnd2() { return uni2 (rng2); }
    std::uniform_real_distribution<float> uni2 { -1.f, 1.f };
    std::minstd_rand rng { 6 };
    std::uniform_real_distribution<float> uni { -1.f, 1.f };
};
}
