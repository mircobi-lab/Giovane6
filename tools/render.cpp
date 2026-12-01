// Giovane6 - prova del motore senza JUCE: accordi, basso, arpeggio; scrive WAV stereo e controlla i livelli.
#include "Synth.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace giovane6;
static const int SR = 48000;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const uint32_t n = (uint32_t) L.size();
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + n * 4); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (SR); u32 (SR * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (n * 4);
    for (uint32_t i = 0; i < n; ++i) for (float x : { L[i], R[i] }) u16 ((uint16_t) (int16_t) std::lround (std::fmax (-1.f, std::fmin (1.f, x)) * 32767.f));
    std::fclose (f);
}

struct Ev { double t; int note; bool on; };
static void play (const char* name, Params p, std::vector<Ev> ev, double len, const std::string& dir)
{
    Synth s; s.prepare (SR); s.setParams (p);
    std::vector<float> L ((size_t) (len * SR)), R (L.size());
    size_t e = 0; float pk = 0; bool bad = false;
    for (size_t i = 0; i < L.size(); i += 64)
    {
        const double t = (double) i / SR;
        while (e < ev.size() && ev[e].t <= t) { if (ev[e].on) s.noteOn (ev[e].note, 100); else s.noteOff (ev[e].note); ++e; }
        const int n = (int) std::min<size_t> (64, L.size() - i);
        s.render (&L[i], &R[i], n);
    }
    double rms = 0;
    for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i])) bad = true; pk = std::fmax (pk, std::fabs (L[i])); rms += L[i] * L[i]; }
    std::printf ("%-14s picco %.2f  rms %5.1f dB %s\n", name, pk, 10 * std::log10 (rms / L.size() + 1e-12), bad ? "NAN!" : "");
    writeWav (dir + "/" + name + ".wav", L, R);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<Ev> chords;
    const int prog[4][4] = { { 57, 60, 64, 69 }, { 53, 57, 60, 65 }, { 55, 59, 62, 67 }, { 52, 55, 59, 64 } };
    for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) { chords.push_back ({ c * 1.0, prog[c][k], true }); chords.push_back ({ c * 1.0 + 0.9, prog[c][k], false }); }
    std::sort (chords.begin(), chords.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });

    Params strings; strings.pulse = true; strings.saw = true; strings.pwm = 0.6f; strings.pwmMode = 0; strings.lfoRate = 0.35f;
    strings.cutoff = 0.62f; strings.envAmt = 0.15f; strings.attack = 0.45f; strings.release = 0.55f; strings.chorus = 2; strings.hpf = 0.2f;
    play ("archi", strings, chords, 5, dir);

    Params brass; brass.saw = true; brass.cutoff = 0.35f; brass.res = 0.25f; brass.envAmt = 0.55f; brass.attack = 0.25f; brass.decay = 0.45f; brass.sustain = 0.6f; brass.chorus = 1;
    play ("ottoni", brass, chords, 5, dir);

    std::vector<Ev> bass; const int bl[8] = { 33, 33, 45, 33, 36, 36, 38, 40 };
    for (int i = 0; i < 16; ++i) { bass.push_back ({ i * 0.25, bl[i % 8], true }); bass.push_back ({ i * 0.25 + 0.18, bl[i % 8], false }); }
    std::sort (bass.begin(), bass.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    Params b; b.saw = false; b.pulse = true; b.sub = 0.8f; b.cutoff = 0.3f; b.res = 0.5f; b.envAmt = 0.45f; b.decay = 0.3f; b.sustain = 0.2f; b.chorus = 0; b.range = 0;
    play ("basso", b, bass, 4.5, dir);

    Params arp = strings; arp.arpOn = true; arp.arpRange = 2; arp.arpMode = 1; arp.arpRate = 0.55f; arp.attack = 0; arp.decay = 0.3f; arp.sustain = 0.3f; arp.chorus = 1;
    play ("arpeggio", arp, chords, 5, dir);

    Params res; res.saw = true; res.cutoff = 0.4f; res.res = 1.f; res.envAmt = 0.4f; res.chorus = 0;
    play ("risonanza_max", res, chords, 5, dir);

    // 12 voci tutte insieme, il caso peggiore per il livello
    std::vector<Ev> big; for (int k = 0; k < 12; ++k) big.push_back ({ 0.0, 36 + k * 4, true });
    Params full = strings; full.voices = 12; full.cutoff = 1.f; full.attack = 0;
    play ("dodici_voci", full, big, 2, dir);
    return 0;
}
