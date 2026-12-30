// Giovane6 - suona un preset per volta con il processore vero e scrive i WAV: serve a pareggiare i livelli del banco.
// Uso: Giovane6Bank <cartella> [primo preset]
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    Giovane6Processor proc;
    const double sr = 48000.0; const int block = 256;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "."));
    dir.createDirectory();
    for (int p = argc > 2 ? std::atoi (argv[2]) : 0; p < proc.getNumPrograms(); ++p)
    {
        proc.requestPanic();
        proc.setCurrentProgram (p);
        const auto name = proc.getProgramName (p);
        const bool low = name.contains ("BASSO"), mono = low || name.contains ("SOLISTA");
        struct E { double t; int note; bool on; };
        std::vector<E> ev;
        auto n = [&] (double t, double len, int note) { ev.push_back ({ t, note, true }); ev.push_back ({ t + len, note, false }); };
        if (mono)
        {
            const int line[] = { 0, 0, 12, 7, 3, 5, 7, 10 };
            for (int i = 0; i < 8; ++i) n (i * .5, low ? .32 : .52, (low ? 40 : 62) + line[i]);
        }
        else
        {
            const int ch[2][5] = { { 45, 57, 60, 64, 71 }, { 41, 57, 60, 65, 67 } };
            for (int c = 0; c < 2; ++c) for (int k : ch[c]) n (c * 2.2, 2.0, k);
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const E& a, const E& b) { return a.t < b.t; });
        const int total = (int) (sr * 6.0);
        juce::AudioBuffer<float> all (2, total);
        size_t e = 0;
        for (int i = 0; i + block <= total; i += block)
        {
            juce::MidiBuffer m;
            while (e < ev.size() && ev[e].t * sr < i + block)
            {
                const int at = juce::jlimit (0, block - 1, (int) (ev[e].t * sr) - i);
                m.addEvent (ev[e].on ? juce::MidiMessage::noteOn (1, ev[e].note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, ev[e].note), at); ++e;
            }
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, i, block);
            proc.processBlock (b, m);
        }
        double sum = 0; float pk = 0; bool bad = false;
        const int body = (int) (sr * 4.2);
        for (int i = 0; i < total; ++i) { const float x = all.getSample (0, i); if (! std::isfinite (x)) bad = true; pk = juce::jmax (pk, std::abs (x)); if (i < body) sum += x * x; }
        std::printf ("%2d %-24s picco %.2f  rms %6.1f dB %s\n", p, name.toRawUTF8(), pk, 10 * std::log10 (sum / body + 1e-12), bad ? "NAN!" : "");
        const auto f = dir.getChildFile (juce::String (p + 1).paddedLeft ('0', 2) + " " + name.replace ("&", "E") + ".wav");
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
        juce::WavAudioFormat wav;
        if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (all, 0, total);
    }
    return 0;
}
