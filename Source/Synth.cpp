#include "Synth.h"
#include <algorithm>
#include <cmath>

namespace giovane6
{
namespace
{
constexpr float pi = 3.14159265358979f;

// correzione polyBLEP per i salti della forma d'onda (meno aliasing)
inline float blep (double t, double dt)
{
    if (t < dt) { const double x = t / dt; return (float) (x + x - x * x - 1.0); }
    if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
    return 0.f;
}
inline double wrap (double x) { return x - std::floor (x); }

// tempi degli inviluppi: curva esponenziale come i cursori dell'epoca
float envTime (float v, float minS, float maxS) { return minS * std::pow (maxS / minS, v); }
}

void Synth::prepare (double rate)
{
    sr = rate;
    dl.assign ((size_t) std::ceil (sr * 0.02), 0.f);
    dlPos = 0;
    for (auto& b : bbd) b.buf.assign ((size_t) std::ceil (sr * 0.012) + 4, 0.f);
    panic();
}

void Synth::panic()
{
    for (auto& x : v) x = Voice {};
    held.clear(); sustained.clear(); arpNotes.clear();
    arpIndex = -1; arpPlaying = -1; keysDown = 0; sustainDown = false;
    bend = 0; wheel = 0; lfoFade = 0;
    std::fill (dl.begin(), dl.end(), 0.f);
    bbdL = bbdR = bbd2L = bbd2R = 0;
    for (auto& b : bbd) { std::fill (b.buf.begin(), b.buf.end(), 0.f); b.f = {}; b.delay = 0; }
    fxFeedback = 0; lastNote = -1; channelTouch = 0;
}

int Synth::activeVoices() const
{
    int n = 0;
    for (auto& x : v) if (x.envStage != 0) ++n;
    return n;
}

std::array<bool, Synth::maxVoices> Synth::voiceOn() const
{
    std::array<bool, maxVoices> a {};
    for (int i = 0; i < maxVoices; ++i) a[(size_t) i] = v[(size_t) i].envStage != 0 && v[(size_t) i].gate;
    return a;
}

// ---------------------------------------------------------------- tastiera
void Synth::noteOn (int note, int velocity)
{
    if (keysDown == 0 && arpNotes.empty()) lfoFade = 0;     // LFO AUTO: il ritardo riparte con un tasto dopo il silenzio
    ++keysDown;
    held.erase (std::remove (held.begin(), held.end(), note), held.end());
    held.push_back (note);
    if (prm.arpOn)
    {
        if (prm.hold && keysDown == 1) arpNotes.clear();     // con HOLD, un accordo nuovo sostituisce il vecchio
        if (std::find (arpNotes.begin(), arpNotes.end(), note) == arpNotes.end()) arpNotes.push_back (note);
        std::sort (arpNotes.begin(), arpNotes.end());
        if (arpIndex < 0) arpClock = 1.0;                       // primo tasto: parte subito
        return;
    }
    trigger (note, velocity);
}

void Synth::noteOff (int note)
{
    keysDown = std::max (0, keysDown - 1);
    held.erase (std::remove (held.begin(), held.end(), note), held.end());
    if (prm.arpOn)
    {
        if (! prm.hold && ! sustainDown) arpNotes.erase (std::remove (arpNotes.begin(), arpNotes.end(), note), arpNotes.end());
        return;
    }
    if (prm.voiceMode == 2 && ! held.empty())
    {
        // UNISON: torna alla nota ancora premuta senza far ripartire l'inviluppo
        bool sounding = false;
        for (auto& x : v) if (x.gate && x.note == note) { stealGlide (x, held.back()); x.note = held.back(); sounding = true; }
        if (sounding) lastNote = held.back();
        return;
    }
    if (sustainDown || prm.hold) { sustained.push_back (note); return; }
    releaseVoice (note);
}

void Synth::sustain (bool down)
{
    sustainDown = down;
    if (! down)
    {
        if (! prm.hold) for (int n : sustained) if (std::find (held.begin(), held.end(), n) == held.end()) releaseVoice (n);
        if (! prm.hold) sustained.clear();
        if (prm.arpOn && ! prm.hold)
            arpNotes.erase (std::remove_if (arpNotes.begin(), arpNotes.end(), [this] (int n) { return std::find (held.begin(), held.end(), n) == held.end(); }), arpNotes.end());
    }
}

void Synth::stealGlide (Voice& x, int newNote)
{
    const int from = prm.voiceMode == 2 && x.note >= 0 ? x.note : (x.lastNote >= 0 ? (int) x.lastNote : lastNote);
    if (prm.glide < 0.001f || from < 0) { x.glideOff = 0; x.glideStep = 0; return; }
    x.glideOff += (float) (from - newNote);
    x.glideStep = std::abs (x.glideOff) / (prm.glide * prm.glide * 5.f * (float) sr);   // tempo fisso, fino a 5 secondi
}

void Synth::trigger (int note, int vel)
{
    const int nv = std::clamp (prm.voices, 1, maxVoices);
    if (prm.voiceMode == 0) { startVoice (note, vel); lastNote = note; return; }
    // da 0 a 0,8 fino a +/-30 centesimi come nel manuale del POLYEIGHT, poi si allarga ancora un po'
    const float cents = prm.detune <= 0.8f ? prm.detune / 0.8f * 30.f : 30.f + (prm.detune - 0.8f) * 60.f;
    if (prm.voiceMode == 1)
    {
        for (int l = 0; l < 2; ++l) startVoice (note, vel, l + 1);
        for (auto& x : v) if (x.note == note && x.layer > 0) x.detune = (x.layer == 1 ? -0.5f : 0.5f) * cents / 100.f;
        lastNote = note;
        return;
    }
    for (int i = 0; i < nv; ++i)
    {
        auto& x = v[(size_t) i];
        if (x.gate || x.envStage != 0) { stealGlide (x, note); x.note = note; }
        else { x.lastNote = (float) lastNote; }
        x.layer = 10 + i;
        const bool idle = x.envStage == 0;
        x.gate = true; x.vel = vel / 127.f; x.age = ++counter; x.envStage = 1; x.touch = channelTouch;
        if (idle)
        {
            x.env = 0; x.s = {}; x.hpS = 0; x.inPrev = 0; x.phase = rnd2() * 0.5 + 0.5; x.subPhase = 0; x.glideOff = 0;
            x.note = -1; stealGlide (x, note); x.note = note;
        }
        const float pos = nv > 1 ? 2.f * (float) i / (float) (nv - 1) - 1.f : 0.f;
        x.detune = pos * cents / 100.f;
        x.driftTarget = rnd2() * 0.04f * prm.analog; x.cutSpread = rnd2() * 0.12f * prm.analog;
        x.tuneOff = rnd2() * 0.05f * prm.analog; x.curve = rnd2() * 0.1f * prm.analog; x.pwOff = rnd2() * 0.03f * prm.analog; x.envScale = 1.f + rnd2() * 0.12f * prm.analog;
    }
    lastNote = note;
}

void Synth::startVoice (int note, int vel, int layer)
{
    const int nv = std::clamp (prm.voices, 1, maxVoices);
    // stessa nota gia' suonata: riusa la voce; altrimenti la prima libera, poi la piu' vecchia
    Voice* best = nullptr;
    for (int i = 0; i < nv; ++i) if (v[(size_t) i].note == note && v[(size_t) i].layer == layer && v[(size_t) i].envStage != 0) best = &v[(size_t) i];
    if (! best) for (int i = 0; i < nv; ++i) if (v[(size_t) i].envStage == 0) { if (! best || v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    if (! best) for (int i = 0; i < nv; ++i) if (! v[(size_t) i].gate) { if (! best || v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    if (! best) { best = &v[0]; for (int i = 0; i < nv; ++i) if (v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    auto& x = *best;
    const bool wasIdle = x.envStage == 0;
    stealGlide (x, note);
    x.layer = layer; x.detune = 0; x.lastNote = (float) note; x.touch = channelTouch;
    x.note = note; x.gate = true; x.vel = vel / 127.f; x.age = ++counter;
    x.envStage = 1;
    if (wasIdle) { x.env = 0; x.s = {}; x.hpS = 0; x.phase = uni (rng) * 0.5 + 0.5; x.subPhase = 0; }
    // ogni voce un po' diversa, come i componenti di una volta
    x.driftTarget = uni (rng) * 0.04f * prm.analog;
    x.cutSpread = uni (rng) * 0.12f * prm.analog;
    // tolleranze dei componenti per il carattere P8
    x.tuneOff = rnd2() * 0.05f * prm.analog; x.curve = rnd2() * 0.1f * prm.analog;
    x.pwOff = rnd2() * 0.03f * prm.analog; x.envScale = 1.f + rnd2() * 0.12f * prm.analog;
    if (wasIdle) x.inPrev = 0;
}

void Synth::releaseVoice (int note)
{
    for (auto& x : v) if (x.note == note && x.gate) x.gate = false, x.envStage = x.envStage ? 3 : 0;
}

// ---------------------------------------------------------------- arpeggio
void Synth::arpStep()
{
    if (arpPlaying >= 0) { releaseVoice (arpPlaying); arpPlaying = -1; }
    if (arpNotes.empty()) { arpIndex = -1; return; }
    std::vector<int> seq;
    for (int o = 0; o < std::clamp (prm.arpRange, 1, 3); ++o) for (int n : arpNotes) seq.push_back (n + 12 * o);
    const int len = (int) seq.size();
    if (prm.arpMode == 0) arpIndex = (arpIndex + 1) % len;
    else if (prm.arpMode == 2) arpIndex = arpIndex <= 0 ? len - 1 : arpIndex - 1;
    else
    {
        if (len == 1) arpIndex = 0;
        else
        {
            if (arpIndex < 0) { arpIndex = 0; arpDir = 1; }
            else
            {
                arpIndex += arpDir;
                if (arpIndex >= len) { arpIndex = len - 2; arpDir = -1; }
                if (arpIndex < 0) { arpIndex = 1; arpDir = 1; }
            }
        }
    }
    arpIndex = std::clamp (arpIndex, 0, len - 1);
    arpPlaying = seq[(size_t) arpIndex];
    trigger (arpPlaying, 100);
}

// ---------------------------------------------------------------- una voce
float Synth::renderVoice (Voice& x, float lfo, float noise)
{
    const auto& p = prm;
    const bool p8 = p.model == 1;
    // inviluppo ADSR; P8: da 1 ms a 15 s per ogni tempo, come da manuale del POLYEIGHT
    const float a = p8 ? envTime (p.attack, 0.001f, 15.f) * x.envScale * 0.87f : envTime (p.attack, 0.001f, 3.f),
                d = p8 ? envTime (p.decay, 0.001f, 15.f) * x.envScale * 0.5f : envTime (p.decay, 0.002f, 12.f),      // tempo per scendere all'1%
                r = p8 ? envTime (p.release, 0.001f, 15.f) * x.envScale * 0.5f : envTime (p.release, 0.002f, 12.f);
    switch (x.envStage)
    {
        case 1: x.env += (1.25f - x.env) * (1.f - std::exp (-1.f / (a * (float) sr) * 1.4f));
                if (x.env >= 1.f) { x.env = 1.f; x.envStage = 2; } break;
        case 2: x.env += (p.sustain - x.env) * (1.f - std::exp (-1.f / (d * (float) sr) * 2.3f)); break;
        case 3: x.env += (0.f - x.env) * (1.f - std::exp (-1.f / (r * (float) sr) * 2.3f));
                break;
        default: break;
    }
    x.gateEnv += ((x.gate ? 1.f : 0.f) - x.gateEnv) * 0.01f;
    const float amp = p.vcaGate ? x.gateEnv : x.env;
    if (x.envStage == 3 && amp < 1e-4f && (! p.vcaGate || x.gateEnv < 1e-4f)) { x.envStage = 0; x.note = -1; return 0.f; }

    // DCO
    x.drift += (x.driftTarget - x.drift) * 0.00002f;
    if (x.glideOff != 0.f) x.glideOff = std::abs (x.glideOff) <= x.glideStep ? 0.f : x.glideOff - std::copysign (x.glideStep, x.glideOff);
    float vco = 0.f;
    if (p8)
    {
        // VCO: ogni voce ha la sua intonazione e si muove piano, mai due note uguali
        if (std::abs (x.wander - x.wanderTarget) < 0.002f) x.wanderTarget = rnd2() * 0.06f * p.analog;
        x.wander += (x.wanderTarget - x.wander) * 0.7f / (float) sr;
        vco = x.wander + x.tuneOff + rnd2() * 0.006f * p.analog;
    }
    const float semis = (float) (x.note - 69 + 12 * (p.octave + (p.range - 1)))
                        + lfo * (p.dcoLfo * p.dcoLfo * 6.f + wheel * p.modWheelDepth * 0.7f) + bend * p.bendDco * 12.f + x.drift + x.glideOff + x.detune + vco;
    const double hz = 440.0 * std::pow (2.0, semis / 12.0);
    const double dt = std::min (0.45, hz / sr);
    x.phase += dt;
    bool wrapped = false;
    if (x.phase >= 1.0) { x.phase -= 1.0; wrapped = true; }
    if (wrapped) { x.subPhase += 0.5; if (x.subPhase >= 1.0) { x.subPhase -= 1.0; x.subPhase4 = x.subPhase4 > 0.25 ? 0.0 : 0.5; } }
    const double t = x.phase;

    float out = 0.f;
    if (p.saw) out += (float) (2.0 * t - 1.0) - blep (t, dt);
    if (p.saw && p8) out += x.curve * (float) (4.0 * t * (1.0 - t) - 2.0 / 3.0);      // rampa non proprio dritta
    if (p.pulse)
    {
        float mod = p.pwmMode == 0 ? (lfo * 0.5f + 0.5f) : (p.pwmMode == 1 ? 1.f : x.env);
        if (p.pwmFree) mod = pwmOut;
        const float pwTarget = 0.5f - 0.46f * p.pwm * mod + (p8 ? x.pwOff : 0.f);
        x.pwSmooth += (pwTarget - x.pwSmooth) * 0.01f;
        const double pw = x.pwSmooth;
        float sq = t < pw ? 1.f : -1.f;
        sq += blep (t, dt);
        sq -= blep (wrap (t - pw + 1.0), dt);
        if (p8) sq -= (float) (2.0 * pw - 1.0);                    // niente continua: il condensatore d'uscita la toglie
        out += sq * 0.9f;
    }
    if (p.sub > 0)
    {
        // quadra un'ottava sotto, con i salti corretti come sopra
        const double ts = p.subOct == 1 ? x.subPhase4 + (x.subPhase + t * 0.5) * 0.5 : x.subPhase + t * 0.5,
                     dts = p.subOct == 1 ? dt * 0.25 : dt * 0.5;
        float sq = ts < 0.5 ? 1.f : -1.f;
        sq += blep (ts, dts);
        sq -= blep (wrap (ts + 0.5), dts);
        out += sq * p.sub * 0.85f;
    }
    out += noise * p.noise * 0.9f;

    // HPF: un polo, da spento a circa 3,5 kHz
    if (p.hpf > 0.01f)
    {
        const float fc = 40.f * std::pow (2.f, p.hpf * 6.5f);
        const float g = std::tan (pi * std::min (fc, (float) sr * 0.45f) / (float) sr), G = g / (1 + g);
        const float vv = (out - x.hpS) * G, lp = vv + x.hpS;
        x.hpS = lp + vv;
        out -= lp;
    }

    // VCF: 4 poli a ritardo zero con saturazione sul ritorno
    const float envSigned = p.envInvert ? -x.env : x.env;
    x.touchSm += (x.touch - x.touchSm) * 0.002f;
    const float velGain = 1.f - p.velVca * (1.f - x.vel);
    const float trem = p.lfoVca > 0.f ? 1.f - p.lfoVca * (0.5f - 0.5f * lfo) : 1.f;
    if (p8)
    {
        // taratura: CUTOFF 0 = 17 Hz, 10 = 21,5 kHz (note di servizio: 10-25 Hz e 19-24 kHz);
        // EG INT fino a 10 ottave e KBD TRACK fino al 150% (manuale POLYEIGHT)
        const float o = p.cutoff * 10.3f + envSigned * p.envAmt * 10.f + lfo * p.vcfLfo * 4.f + ((float) (x.note - 60) + x.glideOff) / 12.f * p.kybd * 1.5f
                        + bend * p.bendVcf * 3.f + (x.vel - 0.7f) * p.velVcf * 4.f + x.touchSm * p.touchVcf * 4.f + x.cutSpread;
        const float y8 = filterP8 (x, out, std::clamp (17.f * std::pow (2.f, o), 10.f, 21500.f), p.res);
        // VCA: un filo di seconda armonica sui picchi, come un OTA non bilanciato
        const float z = y8 * amp;
        return (z + 0.03f * z * z) * velGain * trem;
    }
    float octs = p.cutoff * 11.f + envSigned * p.envAmt * 8.f + lfo * p.vcfLfo * 3.f
                 + (float) (x.note - 60) / 12.f * p.kybd + bend * p.bendVcf * 3.f + (x.vel - 0.7f) * p.velVcf * 4.f + x.cutSpread + x.touchSm * p.touchVcf * 4.f;
    const float fc = std::clamp (14.f * std::pow (2.f, octs), 10.f, (float) sr * 0.42f);
    const float g = std::tan (pi * fc / (float) sr), G = g / (1 + g);
    const float k = p.res * p.res * 4.6f;      // oltre 4 il filtro fischia da solo
    const float S = (G * G * G * x.s[0] + G * G * x.s[1] + G * x.s[2] + x.s[3]) / (1 + g);
    float u = (out * (1.f + 0.35f * k) - k * S) / (1 + k * G * G * G * G);
    u = std::tanh (u * 0.8f) * 1.25f;
    float y = u;
    for (auto& st : x.s) { const float vv = (y - st) * G, lp = vv + st; st = lp + vv; y = lp; }

    // VCA
    return y * amp * velGain * trem;
}

// ---------------------------------------------------------------- filtro P8
// Quattro celle in cascata che saturano ognuna per conto suo (scala di transistor migliorata, tipo 2044), a tempo di
// campionamento doppio. La risonanza toglie bassi, come nel chip vero, e il filtro oscilla da circa 8 in su.
float Synth::filterP8 (Voice& x, float in, float fc, float res)
{
    auto tx = [] (float a) { const float q = a * a; return q >= 9.f ? 1.f / std::abs (a) : (27.f + q) / (27.f + 9.f * q); };   // tanh (a) / a
    const float g = std::tan (pi * std::min (fc, (float) sr * 0.9f) / (2.f * (float) sr));
    // corsa lenta all'inizio e ripida vicino all'oscillazione (4 = innesco), manopola 8 = innesco
    const float k = res <= 0.8f ? 4.f * std::pow (res / 0.8f, 1.35f) : 4.f + (res - 0.8f) * 2.5f;
    constexpr float drive = 0.55f;
    float acc = 0.f;
    for (int os = 0; os < 2; ++os)
    {
        const float u0 = drive * (os == 0 ? 0.5f * (in + x.inPrev) : in);
        const float t0 = tx (u0 - k * x.s[3]);
        const float t1 = tx (x.s[0]), t2 = tx (x.s[1]), t3 = tx (x.s[2]), t4 = tx (x.s[3]);
        const float g1 = 1.f / (1.f + g * t1), g2 = 1.f / (1.f + g * t2), g3 = 1.f / (1.f + g * t3), g4 = 1.f / (1.f + g * t4);
        // y4 = A + B * y4, risolto senza ritardo
        const float f1 = g * t0 * g1, f2 = g * t1 * g2, f3 = g * t2 * g3, f4 = g * t3 * g4;
        const float A = g4 * x.s[3] + f4 * (g3 * x.s[2] + f3 * (g2 * x.s[1] + f2 * (g1 * x.s[0] + f1 * u0)));
        const float y4 = A / (1.f + k * f1 * f2 * f3 * f4);
        const float y1 = g1 * x.s[0] + f1 * (u0 - k * y4), y2 = g2 * x.s[1] + f2 * y1, y3 = g3 * x.s[2] + f3 * y2;
        x.s[0] = 2.f * y1 - x.s[0]; x.s[1] = 2.f * y2 - x.s[1]; x.s[2] = 2.f * y3 - x.s[2]; x.s[3] = 2.f * y4 - x.s[3];
        acc += y4;
    }
    x.inPrev = in;
    return acc * 0.5f / drive;
}

// ---------------------------------------------------------------- effetti P8
// Tre linee BBD da 512 celle: ritardo = 512 x periodo di clock / 2. I periodi vengono dalle note di servizio
// del Polysix (chorus 10-19 us, phase 1,5-10 us, ensemble 6-27 us). Le velocita' dei generatori non sono pubblicate:
// quelle qui sotto sono scelte a orecchio dalla descrizione del manuale (chorus e phase: piu' veloce = meno profondo).
void Synth::effectsP8 (float mono, float& l, float& r)
{
    const float amt = prm.fxAmount, two = 2.f * pi;
    const double w = prm.fx == 1 ? 0.25 * std::pow (24.0, (double) amt) : prm.fx == 2 ? 0.08 * std::pow (60.0, (double) amt) : 0.6;
    fxPhase += w / sr; if (fxPhase >= 1) fxPhase -= 1;
    fxPhase2 += 5.8 / sr; if (fxPhase2 >= 1) fxPhase2 -= 1;
    const float depth = 1.f - 0.75f * amt;
    constexpr float cell = 256.e-6f;                      // secondi di ritardo per microsecondo di clock
    float out[3] {};
    const int lines = prm.fx == 3 ? 3 : 2;
    const float c = 1.f - std::exp (-two * (prm.fx == 2 ? 14000.f : 9000.f) / (float) sr);
    for (int i = 0; i < lines; ++i)
    {
        auto& b = bbd[(size_t) i];
        const float ph = (float) fxPhase + (float) i / (prm.fx == 3 ? 3.f : 2.f);
        const float s1 = std::sin (two * ph), s2 = std::sin (two * ((float) fxPhase2 + (float) i / 3.f));
        float us;
        if (prm.fx == 1) us = 14.5f + 4.5f * depth * s1;
        else if (prm.fx == 2) us = 1.5f * std::pow (6.7f, 0.5f + 0.5f * depth * s1);
        else us = 16.f + 7.5f * s1 + 1.6f * s2;
        // ingresso: filtro, saturazione dolce e fruscio del BBD
        const float in = mono + (prm.fx == 2 ? fxFeedback * 0.45f : 0.f);
        b.f[0] += (in - b.f[0]) * c; b.f[1] += (b.f[0] - b.f[1]) * c;
        const int size = (int) b.buf.size();
        b.buf[(size_t) b.pos] = std::tanh (b.f[1] * 0.8f) * 1.25f + rnd2() * 0.0012f * prm.chorusNoise;
        const float d = std::clamp (us * cell * (float) sr, 1.f, (float) size - 3.f);
        float pos = (float) b.pos - d; if (pos < 0) pos += (float) size;
        const int i0 = (int) pos % size; const float fr = pos - std::floor (pos);
        const float y = b.buf[(size_t) i0] + (b.buf[(size_t) ((i0 + 1) % size)] - b.buf[(size_t) i0]) * fr;
        b.f[2] += (y - b.f[2]) * c; b.f[3] += (b.f[2] - b.f[3]) * c;
        out[i] = b.f[3];
        b.pos = (b.pos + 1) % size;
    }
    const float wd = prm.fxWidth;
    if (prm.fx == 3)
    {
        const float wet = 0.35f + 0.65f * amt, dry = 1.f - 0.75f * amt;
        const float mid = (out[0] + out[1] + out[2]) * 0.58f, side = (out[0] - out[2]) * 0.7f * wd;
        l = dry * mono + wet * (mid + side); r = dry * mono + wet * (mid - side);
    }
    else
    {
        // mono come lo strumento (WIDTH 0) oppure le due linee aperte a destra e sinistra
        fxFeedback = out[0];
        const float a = out[0], b2 = out[1] * wd + out[0] * (1.f - wd);
        l = 0.72f * (mono + a); r = 0.72f * (mono + b2);
    }
}

// ---------------------------------------------------------------- blocco audio
void Synth::render (float* left, float* right, int n)
{
    const auto& p = prm;
    // P8: da un ciclo ogni 30 secondi a 50 Hz, come da manuale
    const float lfoHz = p.model == 1 ? std::pow (1500.f, p.lfoRate) / 30.f : 0.1f * std::pow (300.f, p.lfoRate);
    const float pwmHz = 0.05f * std::pow (400.f, p.pwmRate);          // fino a 20 Hz (note di servizio)
    const float delayS = p.lfoDelay * p.lfoDelay * (p.model == 1 ? 10.f : 4.f);
    double arpHz = 1.0 * std::pow (24.0, (double) p.arpRate);
    if (p.arpSync)
    {
        static const double beats[] = { 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12, 0.0625 };
        arpHz = p.bpm / 60.0 / beats[std::clamp (p.arpDiv, 0, 7)];
    }
    if (! p.hold && ! sustainDown && ! sustained.empty())       // HOLD spento: lascia andare le note tenute
    {
        for (int nn : sustained) if (std::find (held.begin(), held.end(), nn) == held.end()) releaseVoice (nn);
        sustained.clear();
    }
    if (! p.arpOn && arpPlaying >= 0) { releaseVoice (arpPlaying); arpPlaying = -1; arpIndex = -1; arpNotes.clear(); }

    const int nv = std::clamp (p.voices, 1, maxVoices);
    const float voiceGain = 0.3f * std::sqrt (6.f / (float) nv) * (p.model == 1 ? 1.12f : 1.f) * (p.voiceMode == 2 ? 0.75f : p.voiceMode == 1 ? 0.85f : 1.f);
    const int dlSize = (int) dl.size();
    for (int i = 0; i < n; ++i)
    {
        // arpeggio
        if (p.arpOn)
        {
            arpClock += arpHz / sr;
            if (arpClock >= 1.0) { arpClock -= std::floor (arpClock); arpStep(); }
            else if (arpClock >= 0.5 && arpPlaying >= 0) { releaseVoice (arpPlaying); }
        }
        // LFO triangolare, entra piano dopo il ritardo
        lfoPhase += lfoHz / sr;
        if (lfoPhase >= 1) { lfoPhase -= 1; shValue = rnd2(); }
        float tri = (float) (lfoPhase < 0.5 ? 4 * lfoPhase - 1 : 3 - 4 * lfoPhase);
        switch (p.lfoWave)
        {
            case 1: tri = (float) (1 - 2 * lfoPhase); break;
            case 2: tri = (float) (2 * lfoPhase - 1); break;
            case 3: tri = lfoPhase < 0.5 ? 1.f : -1.f; break;
            case 4: tri = std::sin (2.f * pi * (float) lfoPhase); break;
            case 5: tri = shValue; break;
            default: break;
        }
        if (p.pwmFree)
        {
            pwmPhase += pwmHz / sr; if (pwmPhase >= 1) pwmPhase -= 1;
            pwmOut = (float) (pwmPhase < 0.5 ? 2 * pwmPhase : 2 - 2 * pwmPhase);
        }
        if (p.lfoAuto)
        {
            const bool any = keysDown > 0 || ! arpNotes.empty();
            lfoFade = any ? std::min (1.f, lfoFade + (delayS > 0.01f ? 1.f / (delayS * (float) sr) : 1.f)) : lfoFade;
        }
        else lfoFade = lfoManual ? 1.f : std::max (0.f, lfoFade - 0.0005f);
        lfoOut = tri * lfoFade;
        const float noise = uni (rng);

        float mono = 0.f;
        for (int k = 0; k < nv; ++k) if (v[(size_t) k].envStage != 0) mono += renderVoice (v[(size_t) k], lfoOut, noise);
        mono *= voiceGain * p.vcaLevel;

        // CHORUS: due linee di ritardo modulate al contrario (sinistra e destra), banda limitata come un BBD
        float l = mono, r = mono;
        if (p.fx > 0) effectsP8 (mono, l, r);
        else if (p.chorus > 0)
        {
            dl[(size_t) dlPos] = mono + uni (rng) * 0.0012f * p.chorusNoise;
            const double r1 = 0.4, r2 = 0.6;
            chPhase1 += r1 / sr; if (chPhase1 >= 1) chPhase1 -= 1;
            chPhase2 += r2 / sr; if (chPhase2 >= 1) chPhase2 -= 1;
            auto tr = [] (double ph) { return (float) (ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph); };
            float m, depth;
            if (p.chorus == 1) { m = tr (chPhase1); depth = 0.0016f; }
            else if (p.chorus == 2) { m = tr (chPhase2); depth = 0.0021f; }
            else { m = 0.55f * tr (chPhase1) + 0.45f * tr (chPhase2); depth = 0.0028f; }
            const float centre = 0.0035f;
            auto tap = [&] (float sec)
            {
                const float d = sec * (float) sr;
                float pos = (float) dlPos - d;
                while (pos < 0) pos += (float) dlSize;
                const int i0 = (int) pos; const float fr = pos - (float) i0;
                const float a = dl[(size_t) i0], b = dl[(size_t) ((i0 + 1) % dlSize)];
                return a + (b - a) * fr;
            };
            float wl = tap (centre + depth * m), wr = tap (centre - depth * m);
            // filtro passa-basso a due poli sull'effetto, intorno a 9 kHz
            const float c = 1.f - std::exp (-2.f * pi * 9000.f / (float) sr);
            bbdL += (wl - bbdL) * c; bbd2L += (bbdL - bbd2L) * c;
            bbdR += (wr - bbdR) * c; bbd2R += (bbdR - bbd2R) * c;
            l = mono + bbd2L; r = mono + bbd2R;
            l *= 0.75f; r *= 0.75f;
            dlPos = (dlPos + 1) % dlSize;
        }
        const float vol = p.volume * p.volume * 1.4f;
        left[i] = std::tanh (l * vol);
        right[i] = std::tanh (r * vol);
    }
    lfoManual = false;
}
}
