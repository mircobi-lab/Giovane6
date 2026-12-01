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
    startVoice (note, velocity);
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

void Synth::startVoice (int note, int vel)
{
    const int nv = std::clamp (prm.voices, 1, maxVoices);
    // stessa nota gia' suonata: riusa la voce; altrimenti la prima libera, poi la piu' vecchia
    Voice* best = nullptr;
    for (int i = 0; i < nv; ++i) if (v[(size_t) i].note == note && v[(size_t) i].envStage != 0) best = &v[(size_t) i];
    if (! best) for (int i = 0; i < nv; ++i) if (v[(size_t) i].envStage == 0) { if (! best || v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    if (! best) for (int i = 0; i < nv; ++i) if (! v[(size_t) i].gate) { if (! best || v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    if (! best) { best = &v[0]; for (int i = 0; i < nv; ++i) if (v[(size_t) i].age < best->age) best = &v[(size_t) i]; }
    auto& x = *best;
    const bool wasIdle = x.envStage == 0;
    x.note = note; x.gate = true; x.vel = vel / 127.f; x.age = ++counter;
    x.envStage = 1;
    if (wasIdle) { x.env = 0; x.s = {}; x.hpS = 0; x.phase = uni (rng) * 0.5 + 0.5; x.subPhase = 0; }
    // ogni voce un po' diversa, come i componenti di una volta
    x.driftTarget = uni (rng) * 0.04f * prm.analog;
    x.cutSpread = uni (rng) * 0.12f * prm.analog;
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
    startVoice (arpPlaying, 100);
}

// ---------------------------------------------------------------- una voce
float Synth::renderVoice (Voice& x, float lfo, float noise)
{
    const auto& p = prm;
    // inviluppo ADSR
    const float a = envTime (p.attack, 0.001f, 3.f), d = envTime (p.decay, 0.002f, 12.f), r = envTime (p.release, 0.002f, 12.f);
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
    const float semis = (float) (x.note - 69 + 12 * (p.octave + (p.range - 1)))
                        + lfo * (p.dcoLfo * p.dcoLfo * 6.f + wheel * p.modWheelDepth * 0.7f) + bend * p.bendDco * 12.f + x.drift;
    const double hz = 440.0 * std::pow (2.0, semis / 12.0);
    const double dt = std::min (0.45, hz / sr);
    x.phase += dt;
    bool wrapped = false;
    if (x.phase >= 1.0) { x.phase -= 1.0; wrapped = true; }
    if (wrapped) { x.subPhase += 0.5; if (x.subPhase >= 1.0) x.subPhase -= 1.0; }
    const double t = x.phase;

    float out = 0.f;
    if (p.saw) out += (float) (2.0 * t - 1.0) - blep (t, dt);
    if (p.pulse)
    {
        float mod = p.pwmMode == 0 ? (lfo * 0.5f + 0.5f) : (p.pwmMode == 1 ? 1.f : x.env);
        const float pwTarget = 0.5f - 0.46f * p.pwm * mod;
        x.pwSmooth += (pwTarget - x.pwSmooth) * 0.01f;
        const double pw = x.pwSmooth;
        float sq = t < pw ? 1.f : -1.f;
        sq += blep (t, dt);
        sq -= blep (wrap (t - pw + 1.0), dt);
        out += sq * 0.9f;
    }
    if (p.sub > 0)
    {
        // quadra un'ottava sotto, con i salti corretti come sopra
        const double ts = x.subPhase + t * 0.5, dts = dt * 0.5;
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
    float octs = p.cutoff * 11.f + envSigned * p.envAmt * 8.f + lfo * p.vcfLfo * 3.f
                 + (float) (x.note - 60) / 12.f * p.kybd + bend * p.bendVcf * 3.f + (x.vel - 0.7f) * p.velVcf * 4.f + x.cutSpread;
    const float fc = std::clamp (14.f * std::pow (2.f, octs), 10.f, (float) sr * 0.42f);
    const float g = std::tan (pi * fc / (float) sr), G = g / (1 + g);
    const float k = p.res * p.res * 4.6f;      // oltre 4 il filtro fischia da solo
    const float S = (G * G * G * x.s[0] + G * G * x.s[1] + G * x.s[2] + x.s[3]) / (1 + g);
    float u = (out * (1.f + 0.35f * k) - k * S) / (1 + k * G * G * G * G);
    u = std::tanh (u * 0.8f) * 1.25f;
    float y = u;
    for (auto& st : x.s) { const float vv = (y - st) * G, lp = vv + st; st = lp + vv; y = lp; }

    // VCA
    const float velGain = 1.f - p.velVca * (1.f - x.vel);
    return y * amp * velGain;
}

// ---------------------------------------------------------------- blocco audio
void Synth::render (float* left, float* right, int n)
{
    const auto& p = prm;
    const float lfoHz = 0.1f * std::pow (300.f, p.lfoRate);
    const float delayS = p.lfoDelay * p.lfoDelay * 4.f;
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
    const float voiceGain = 0.3f * std::sqrt (6.f / (float) nv);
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
        if (lfoPhase >= 1) lfoPhase -= 1;
        const float tri = (float) (lfoPhase < 0.5 ? 4 * lfoPhase - 1 : 3 - 4 * lfoPhase);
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
        if (p.chorus > 0)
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
