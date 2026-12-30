#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace giovane6
{
namespace
{
using APVTS = juce::AudioProcessorValueTreeState;
const char* sliderIds[] = { "arprate", "lforate", "lfodelay", "dcolfo", "pwm", "sub", "noise", "hpf", "cutoff", "res", "envamt", "vcflfo", "kybd",
                            "vcalevel", "attack", "decay", "sustain", "release", "chnoise", "benddco", "bendvcf", "volume", "velvcf", "velvca", "analog", "wheel",
                            "detune", "glide", "lfovca", "pwmrate", "fxamount", "fxwidth", "touchvcf" };
const char* boolIds[] = { "arpon", "hold", "arpsync", "pulse", "saw", "envinv", "vcagate", "pwmfree" };
const char* choiceIds[] = { "arpmode", "arprange", "arpdiv", "lfomode", "pwmmode", "range", "chorus", "octave", "voices", "model", "vmode", "suboct", "lfowave", "fx" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    // cursori da 0 a 10 come sul pannello di una volta
    auto ten = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.f, 1); })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 10.f; });
    const Params d;
    auto F = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def, ten)); };
    auto B = [&] (const char* id, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto C = [&] (const char* id, const char* name, StringArray items, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    B ("arpon", "Arpeggio", false); B ("hold", "Hold", false); B ("arpsync", "Arpeggio sync", false);
    C ("arpmode", "Arpeggio mode", { "UP", "U&D", "DOWN" }, 0);
    C ("arprange", "Arpeggio range", { "1 OTT", "2 OTT", "3 OTT" }, 0);
    C ("arpdiv", "Arpeggio division", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" }, 3);
    F ("arprate", "Arpeggio rate", d.arpRate);
    F ("lforate", "LFO rate", d.lfoRate); F ("lfodelay", "LFO delay", d.lfoDelay);
    C ("lfomode", "LFO trigger", { "AUTO", "MANUALE" }, 0);
    F ("dcolfo", "DCO LFO", d.dcoLfo); F ("pwm", "PWM", d.pwm);
    C ("pwmmode", "PWM mode", { "PWM LFO", "PWM MAN", "PWM ENV" }, 0);
    C ("range", "Range", { "16'", "8'", "4'" }, 1);
    B ("pulse", "Pulse", d.pulse); B ("saw", "Saw", d.saw);
    F ("sub", "Sub", d.sub); F ("noise", "Noise", d.noise);
    F ("hpf", "HPF", d.hpf);
    F ("cutoff", "VCF freq", d.cutoff); F ("res", "VCF res", d.res); F ("envamt", "VCF env", d.envAmt); F ("vcflfo", "VCF LFO", d.vcfLfo); F ("kybd", "VCF kybd", d.kybd);
    B ("envinv", "VCF env invert", false);
    B ("vcagate", "VCA gate", false); F ("vcalevel", "VCA level", d.vcaLevel);
    F ("attack", "Attack", d.attack); F ("decay", "Decay", d.decay); F ("sustain", "Sustain", d.sustain); F ("release", "Release", d.release);
    C ("chorus", "Chorus", { "OFF", "I", "II", "I+II" }, 1);
    F ("chnoise", "Chorus noise", d.chorusNoise);
    F ("benddco", "Bend DCO", d.bendDco); F ("bendvcf", "Bend VCF", d.bendVcf);
    C ("octave", "Octave", { "DOWN", "NORMAL", "UP" }, 1);
    F ("volume", "Volume", d.volume);
    F ("velvcf", "Velocity VCF", d.velVcf); F ("velvca", "Velocity VCA", d.velVca);
    F ("analog", "Analog", d.analog); F ("wheel", "Mod wheel", d.modWheelDepth);
    C ("voices", "Voices", { "6", "12", "8" }, 0);
    // dalla 0.2: carattere P8, in coda per non spostare i parametri dei progetti gia' salvati
    C ("model", "Character", { "DCO 82", "VCO P8" }, 0);
    C ("vmode", "Voice mode", { "POLY", "DOUBLE", "UNISON" }, 0);
    C ("suboct", "Sub octave", { "-1 OTT", "-2 OTT" }, 0);
    C ("lfowave", "LFO wave", { "TRI", "SAW", "RAMPA", "QUADRA", "SENO", "S&H" }, 0);
    C ("fx", "BBD effect", { "OFF", "CHORUS", "PHASE", "ENSEMBLE" }, 0);
    B ("pwmfree", "PWM generator", false);
    F ("pwmrate", "PWM generator rate", d.pwmRate); F ("detune", "Detune", d.detune); F ("glide", "Glide", d.glide);
    F ("lfovca", "LFO to VCA", d.lfoVca); F ("fxamount", "BBD speed intensity", d.fxAmount); F ("fxwidth", "BBD width", d.fxWidth);
    F ("touchvcf", "Aftertouch VCF", d.touchVcf);
    return l;
}

namespace
{
void set (APVTS& s, const juce::String& id, float plain)
{
    if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
}
void clear (APVTS& s)
{
    for (auto* p : s.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) r->setValueNotifyingHost (r->getDefaultValue());
}
}

std::vector<Preset> factoryPresets()
{
    std::vector<Preset> v;
    auto add = [&] (const char* name, std::initializer_list<std::pair<const char*, float>> list)
    {
        std::vector<std::pair<const char*, float>> copy (list);
        v.push_back ({ name, [copy] (APVTS& s) { clear (s); for (auto& [id, val] : copy) set (s, id, val); } });
    };
    add ("INIT", {});
    add ("ARCHI GIOVANI",   { { "pulse", 1 }, { "saw", 1 }, { "pwm", .55f }, { "lforate", .35f }, { "hpf", .25f }, { "cutoff", .66f }, { "envamt", .1f },
                              { "attack", .5f }, { "decay", .5f }, { "release", .55f }, { "chorus", 2 } });
    add ("PAD COLLINE",     { { "pulse", 1 }, { "saw", 0 }, { "pwm", .7f }, { "lforate", .25f }, { "cutoff", .5f }, { "res", .2f }, { "envamt", .2f },
                              { "attack", .62f }, { "decay", .7f }, { "sustain", .8f }, { "release", .7f }, { "chorus", 3 }, { "vcflfo", .08f } });
    add ("BASSO SUB",       { { "saw", 0 }, { "pulse", 1 }, { "sub", .85f }, { "range", 0 }, { "cutoff", .3f }, { "res", .45f }, { "envamt", .45f },
                              { "decay", .32f }, { "sustain", .25f }, { "release", .15f }, { "chorus", 0 }, { "kybd", .5f } });
    add ("BASSO TONDO",     { { "saw", 1 }, { "sub", .6f }, { "range", 0 }, { "cutoff", .36f }, { "res", .1f }, { "envamt", .3f }, { "decay", .4f },
                              { "sustain", .4f }, { "release", .12f }, { "chorus", 0 }, { "velvcf", .4f } });
    add ("OTTONI 82",       { { "saw", 1 }, { "cutoff", .36f }, { "res", .22f }, { "envamt", .55f }, { "attack", .3f }, { "decay", .45f }, { "sustain", .62f },
                              { "release", .3f }, { "chorus", 1 }, { "kybd", .4f }, { "velvcf", .3f } });
    add ("PIANO ELETTRICO SINTETICO", { { "pulse", 1 }, { "saw", 0 }, { "pwm", .35f }, { "pwmmode", 2 }, { "cutoff", .45f }, { "envamt", .4f }, { "decay", .6f },
                              { "sustain", 0 }, { "release", .45f }, { "chorus", 1 }, { "velvca", .5f }, { "kybd", .5f } });
    add ("CAMPANA FREDDA",  { { "pulse", 1 }, { "saw", 0 }, { "pwm", .8f }, { "pwmmode", 1 }, { "hpf", .45f }, { "cutoff", .55f }, { "res", .55f },
                              { "envamt", .35f }, { "decay", .62f }, { "sustain", 0 }, { "release", .62f }, { "chorus", 2 } });
    add ("ORGANO DA BALERA", { { "pulse", 1 }, { "saw", 1 }, { "pwm", .2f }, { "pwmmode", 1 }, { "sub", .5f }, { "cutoff", .72f }, { "vcagate", 1 },
                              { "chorus", 3 }, { "dcolfo", .12f }, { "lforate", .55f } });
    add ("SOLISTA VIBRATO", { { "saw", 1 }, { "cutoff", .55f }, { "res", .35f }, { "envamt", .25f }, { "dcolfo", .18f }, { "lforate", .55f }, { "lfodelay", .55f },
                              { "release", .3f }, { "chorus", 1 }, { "octave", 2 } });
    add ("SWEEP LENTO",     { { "saw", 1 }, { "pulse", 1 }, { "pwm", .5f }, { "cutoff", .35f }, { "res", .6f }, { "vcflfo", .35f }, { "lforate", .12f },
                              { "attack", .5f }, { "release", .6f }, { "chorus", 2 } });
    add ("ARPEGGIO NOTTURNO", { { "arpon", 1 }, { "arpmode", 1 }, { "arprange", 1 }, { "arprate", .55f }, { "pulse", 1 }, { "saw", 0 }, { "pwm", .5f },
                              { "cutoff", .42f }, { "res", .45f }, { "envamt", .4f }, { "decay", .35f }, { "sustain", .1f }, { "release", .3f }, { "chorus", 1 } });
    add ("ARPEGGIO A TEMPO", { { "arpon", 1 }, { "arpsync", 1 }, { "arpdiv", 3 }, { "arprange", 2 }, { "saw", 1 }, { "cutoff", .38f }, { "res", .55f },
                              { "envamt", .5f }, { "decay", .28f }, { "sustain", 0 }, { "release", .2f }, { "chorus", 2 } });
    add ("RUMORE DEL MARE", { { "saw", 0 }, { "noise", .9f }, { "cutoff", .4f }, { "res", .5f }, { "vcflfo", .5f }, { "lforate", .1f }, { "attack", .7f },
                              { "release", .75f }, { "chorus", 3 } });
    add ("FISCHIO FILTRO",  { { "saw", 0 }, { "noise", .05f }, { "cutoff", .5f }, { "res", 1 }, { "kybd", 1 }, { "chorus", 1 }, { "release", .4f } });
    add ("PULSE SOTTILE",   { { "saw", 0 }, { "pulse", 1 }, { "pwm", .9f }, { "pwmmode", 1 }, { "hpf", .35f }, { "cutoff", .7f }, { "chorus", 1 }, { "release", .35f } });
    add ("CORO SINTETICO",  { { "pulse", 1 }, { "saw", 1 }, { "pwm", .65f }, { "lforate", .3f }, { "hpf", .3f }, { "cutoff", .48f }, { "res", .3f },
                              { "attack", .55f }, { "release", .6f }, { "chorus", 3 }, { "voices", 1 } });
    add ("PLUCK DI VETRO",  { { "pulse", 1 }, { "saw", 1 }, { "pwm", .3f }, { "cutoff", .3f }, { "res", .4f }, { "envamt", .65f }, { "decay", .35f },
                              { "sustain", 0 }, { "release", .35f }, { "chorus", 2 }, { "kybd", .6f } });
    add ("INVERSO",         { { "saw", 1 }, { "cutoff", .75f }, { "res", .45f }, { "envamt", .45f }, { "envinv", 1 }, { "attack", .4f }, { "decay", .55f },
                              { "sustain", .3f }, { "release", .5f }, { "chorus", 1 } });
    add ("SUPER LARGO 12",  { { "voices", 1 }, { "saw", 1 }, { "pulse", 1 }, { "pwm", .6f }, { "analog", .8f }, { "cutoff", .6f }, { "attack", .4f },
                              { "release", .6f }, { "chorus", 3 } });
    // ---- banco P8: suoni nuovi per il carattere VCO P8, nello stile dei polifonici a 8 voci con ensemble BBD.
    // Attacco, decadimento e rilascio: 0..1 = da 1 ms a 15 s. CUTOFF: 0..1 = da 17 Hz a 21,5 kHz.
    auto p8 = [&] (const char* name, std::initializer_list<std::pair<const char*, float>> list)
    {
        std::vector<std::pair<const char*, float>> copy { { "model", 1 }, { "voices", 2 }, { "chorus", 0 }, { "analog", .45f }, { "attack", .1f }, { "decay", .65f }, { "release", .5f } };
        copy.insert (copy.end(), list);
        v.push_back ({ name, [copy] (APVTS& s) { clear (s); for (auto& [id, val] : copy) set (s, id, val); } });
    };
    p8 ("P8 BASE", { { "volume", .69f } });
    // archi e tappeti
    p8 ("P8 ARCHI ENSEMBLE",    { { "fx", 3 }, { "fxamount", .8f }, { "cutoff", .72f }, { "attack", .56f }, { "release", .68f }, { "sustain", .9f }, { "kybd", .3f }, { "volume", 0.72f } });
    p8 ("P8 ARCHI PWM",         { { "saw", 0 }, { "pulse", 1 }, { "pwm", .7f }, { "pwmfree", 1 }, { "pwmrate", .42f }, { "fx", 3 }, { "fxamount", .55f }, { "cutoff", .68f }, { "attack", .6f }, { "release", .7f }, { "kybd", .3f }, { "volume", 0.64f } });
    p8 ("P8 TAPPETO CALDO",     { { "sub", .45f }, { "fx", 3 }, { "fxamount", .65f }, { "cutoff", .47f }, { "res", .15f }, { "envamt", .14f }, { "attack", .66f }, { "decay", .8f }, { "sustain", .7f }, { "release", .76f }, { "kybd", .35f }, { "touchvcf", .3f }, { "volume", 0.80f } });
    p8 ("P8 PAD LANGHE",        { { "saw", 0 }, { "pulse", 1 }, { "pwm", .6f }, { "pwmfree", 1 }, { "pwmrate", .3f }, { "sub", .3f }, { "fx", 1 }, { "fxamount", .2f }, { "cutoff", .52f }, { "res", .3f }, { "envamt", .12f }, { "attack", .7f }, { "decay", .85f }, { "sustain", .6f }, { "release", .8f }, { "kybd", .4f }, { "volume", 0.82f } });
    p8 ("P8 PAD FASE LENTA",    { { "saw", 1 }, { "fx", 2 }, { "fxamount", .12f }, { "cutoff", .66f }, { "attack", .64f }, { "release", .74f }, { "sustain", .85f }, { "kybd", .3f }, { "volume", 0.75f } });
    p8 ("P8 CORO DI VALLE",     { { "saw", 0 }, { "pulse", 1 }, { "pwm", .35f }, { "pwmfree", 1 }, { "pwmrate", .5f }, { "noise", .06f }, { "fx", 3 }, { "fxamount", .9f }, { "cutoff", .5f }, { "res", .55f }, { "kybd", .5f }, { "attack", .6f }, { "release", .68f }, { "dcolfo", .1f }, { "lforate", .68f }, { "lfodelay", .4f }, { "volume", 0.79f } });
    p8 ("P8 NEBBIA IN PIANURA", { { "sub", .5f }, { "suboct", 1 }, { "noise", .12f }, { "fx", 3 }, { "fxamount", 1 }, { "cutoff", .38f }, { "res", .35f }, { "vcflfo", .18f }, { "lforate", .2f }, { "attack", .8f }, { "release", .86f }, { "kybd", .3f }, { "volume", 0.87f } });
    // ottoni
    p8 ("P8 OTTONI 81",         { { "cutoff", .37f }, { "res", .18f }, { "envamt", .3f }, { "attack", .42f }, { "decay", .72f }, { "sustain", .55f }, { "release", .48f }, { "kybd", .4f }, { "velvcf", .35f }, { "fx", 1 }, { "fxamount", .3f }, { "volume", 0.93f } });
    p8 ("P8 OTTONI DOUBLE",     { { "vmode", 1 }, { "voices", 1 }, { "detune", .3f }, { "cutoff", .39f }, { "res", .12f }, { "envamt", .32f }, { "attack", .44f }, { "decay", .7f }, { "sustain", .6f }, { "release", .5f }, { "kybd", .4f }, { "velvcf", .35f }, { "fx", 3 }, { "fxamount", .3f }, { "volume", 0.83f } });
    p8 ("P8 CORNI LONTANI",     { { "sub", .25f }, { "cutoff", .33f }, { "envamt", .2f }, { "attack", .52f }, { "decay", .75f }, { "sustain", .65f }, { "release", .6f }, { "kybd", .5f }, { "touchvcf", .4f }, { "fx", 1 }, { "fxamount", .15f }, { "volume", 0.94f } });
    // bassi
    p8 ("P8 BASSO UNISON",      { { "vmode", 2 }, { "detune", .35f }, { "range", 0 }, { "cutoff", .38f }, { "res", .3f }, { "envamt", .32f }, { "attack", 0 }, { "decay", .56f }, { "sustain", .35f }, { "release", .4f }, { "kybd", .4f }, { "velvcf", .3f }, { "volume", 0.98f } });
    p8 ("P8 BASSO SUB -2",      { { "saw", 0 }, { "pulse", 1 }, { "sub", .8f }, { "suboct", 1 }, { "cutoff", .4f }, { "res", .2f }, { "envamt", .22f }, { "attack", 0 }, { "decay", .55f }, { "sustain", .4f }, { "release", .38f }, { "kybd", .5f }, { "volume", 1.00f } });
    p8 ("P8 BASSO GOMMA",       { { "range", 0 }, { "sub", .4f }, { "cutoff", .34f }, { "res", .5f }, { "envamt", .4f }, { "attack", 0 }, { "decay", .56f }, { "sustain", .2f }, { "release", .4f }, { "kybd", .45f }, { "velvcf", .35f }, { "volume", 1.00f } });
    // solisti
    p8 ("P8 SOLISTA UNISON",    { { "vmode", 2 }, { "detune", .5f }, { "glide", .16f }, { "cutoff", .58f }, { "res", .25f }, { "envamt", .14f }, { "attack", .05f }, { "sustain", .75f }, { "release", .5f }, { "kybd", .5f }, { "fx", 1 }, { "fxamount", .25f }, { "touchvcf", .3f }, { "volume", 0.93f } });
    p8 ("P8 SOLISTA FISCHIO",   { { "saw", 0 }, { "noise", .04f }, { "cutoff", .56f }, { "res", .92f }, { "kybd", .667f }, { "glide", .14f }, { "vmode", 2 }, { "detune", 0 }, { "dcolfo", 0 }, { "vcflfo", .03f }, { "lforate", .69f }, { "lfodelay", .3f }, { "analog", .05f }, { "attack", .3f }, { "release", .5f }, { "fx", 3 }, { "fxamount", .4f }, { "volume", 0.88f } });
    p8 ("P8 DOUBLE FASE",   { { "vmode", 1 }, { "detune", .75f }, { "saw", 1 }, { "pulse", 1 }, { "pwm", .5f }, { "pwmmode", 2 }, { "cutoff", .56f }, { "res", .45f }, { "envamt", .3f }, { "decay", .68f }, { "sustain", .55f }, { "kybd", .5f }, { "fx", 2 }, { "fxamount", .3f }, { "volume", 1.00f } });
    // tasti e pizzicati
    p8 ("P8 PIANO DI LATTA",    { { "saw", 0 }, { "pulse", 1 }, { "pwm", .55f }, { "pwmmode", 1 }, { "cutoff", .46f }, { "envamt", .22f }, { "attack", 0 }, { "decay", .74f }, { "sustain", 0 }, { "release", .56f }, { "kybd", .5f }, { "velvca", .5f }, { "velvcf", .3f }, { "fx", 1 }, { "fxamount", .35f }, { "volume", 0.74f } });
    p8 ("P8 CLAVI NASALE",      { { "saw", 0 }, { "pulse", 1 }, { "pwm", .85f }, { "pwmmode", 1 }, { "cutoff", .58f }, { "res", .4f }, { "envamt", .22f }, { "attack", 0 }, { "decay", .66f }, { "sustain", .05f }, { "release", .4f }, { "kybd", .55f }, { "velvca", .4f }, { "fx", 2 }, { "fxamount", .4f }, { "volume", 1.00f } });
    p8 ("P8 PLUCK ENSEMBLE",    { { "cutoff", .44f }, { "res", .3f }, { "envamt", .36f }, { "attack", 0 }, { "decay", .64f }, { "sustain", 0 }, { "release", .56f }, { "kybd", .5f }, { "velvcf", .3f }, { "fx", 3 }, { "fxamount", .6f }, { "volume", 1.00f } });
    p8 ("P8 ORGANO A NASTRO",   { { "saw", 0 }, { "pulse", 1 }, { "sub", .55f }, { "cutoff", .56f }, { "vcagate", 1 }, { "kybd", .5f }, { "fx", 2 }, { "fxamount", .72f }, { "volume", 0.60f } });
    p8 ("P8 CAMPANA VETRO",     { { "saw", 0 }, { "pulse", 1 }, { "pwm", .75f }, { "pwmmode", 1 }, { "range", 2 }, { "cutoff", .48f }, { "res", .74f }, { "envamt", .2f }, { "attack", 0 }, { "decay", .78f }, { "sustain", 0 }, { "release", .76f }, { "kybd", .667f }, { "velvca", .4f }, { "fx", 1 }, { "fxamount", .2f }, { "volume", 1.00f } });
    // ritmo e movimento
    p8 ("P8 ARPEGGIO PARK",     { { "arpon", 1 }, { "arpsync", 1 }, { "arpdiv", 3 }, { "arprange", 1 }, { "arpmode", 0 }, { "saw", 0 }, { "pulse", 1 }, { "pwm", .3f }, { "pwmfree", 1 }, { "pwmrate", .4f }, { "cutoff", .48f }, { "res", .42f }, { "envamt", .3f }, { "attack", 0 }, { "decay", .58f }, { "sustain", .2f }, { "release", .48f }, { "kybd", .4f }, { "fx", 3 }, { "fxamount", .45f }, { "volume", 1.00f } });
    p8 ("P8 S&H ROBOT",         { { "lfowave", 5 }, { "lforate", .74f }, { "vcflfo", .55f }, { "cutoff", .46f }, { "res", .6f }, { "kybd", .4f }, { "fx", 1 }, { "fxamount", .3f }, { "release", .55f }, { "volume", 0.96f } });
    p8 ("P8 TREMOLO CALDO",     { { "lfovca", .7f }, { "lfowave", 4 }, { "lforate", .7f }, { "saw", 0 }, { "pulse", 1 }, { "sub", .3f }, { "cutoff", .5f }, { "envamt", .08f }, { "sustain", .7f }, { "release", .55f }, { "kybd", .4f }, { "fx", 1 }, { "fxamount", .15f }, { "volume", 0.77f } });
    return v;
}

juce::File presetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MBStudio91").getChildFile ("Giovane6");
    f.createDirectory();
    return f;
}
}

using namespace giovane6;

Giovane6Processor::Giovane6Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "Giovane6", createLayout())
{
    for (auto* id : sliderIds) raw[id] = params.getRawParameterValue (id);
    for (auto* id : boolIds) raw[id] = params.getRawParameterValue (id);
    for (auto* id : choiceIds) raw[id] = params.getRawParameterValue (id);
    presets = factoryPresets();
}

bool Giovane6Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Giovane6Processor::prepareToPlay (double sampleRate, int) { synth.prepare (sampleRate); }

Params Giovane6Processor::readParams()
{
    Params s;
    auto f = [this] (const char* id) { return p (id)->load(); };
    auto b = [this] (const char* id) { return p (id)->load() > 0.5f; };
    auto i = [this] (const char* id) { return juce::roundToInt (p (id)->load()); };
    s.arpOn = b ("arpon"); s.hold = b ("hold"); s.arpSync = b ("arpsync"); s.arpMode = i ("arpmode"); s.arpRange = i ("arprange") + 1; s.arpDiv = i ("arpdiv"); s.arpRate = f ("arprate");
    s.lfoRate = f ("lforate"); s.lfoDelay = f ("lfodelay"); s.lfoAuto = i ("lfomode") == 0;
    s.dcoLfo = f ("dcolfo"); s.pwm = f ("pwm"); s.pwmMode = i ("pwmmode"); s.range = i ("range"); s.pulse = b ("pulse"); s.saw = b ("saw"); s.sub = f ("sub"); s.noise = f ("noise");
    s.hpf = f ("hpf");
    s.cutoff = f ("cutoff"); s.res = f ("res"); s.envAmt = f ("envamt"); s.vcfLfo = f ("vcflfo"); s.kybd = f ("kybd"); s.envInvert = b ("envinv");
    s.vcaGate = b ("vcagate"); s.vcaLevel = f ("vcalevel");
    s.attack = f ("attack"); s.decay = f ("decay"); s.sustain = f ("sustain"); s.release = f ("release");
    s.chorus = i ("chorus"); s.chorusNoise = f ("chnoise");
    s.bendDco = f ("benddco"); s.bendVcf = f ("bendvcf"); s.octave = i ("octave") - 1; s.volume = f ("volume");
    s.velVcf = f ("velvcf"); s.velVca = f ("velvca"); s.analog = f ("analog"); s.modWheelDepth = f ("wheel");
    { const int nv = i ("voices"); s.voices = nv == 1 ? 12 : nv == 2 ? 8 : 6; }
    s.model = i ("model"); s.voiceMode = i ("vmode"); s.subOct = i ("suboct"); s.lfoWave = i ("lfowave"); s.fx = i ("fx");
    s.pwmFree = b ("pwmfree"); s.pwmRate = f ("pwmrate"); s.detune = f ("detune"); s.glide = f ("glide"); s.lfoVca = f ("lfovca");
    s.fxAmount = f ("fxamount"); s.fxWidth = f ("fxwidth"); s.touchVcf = f ("touchvcf");
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) s.bpm = *bpm;
    return s;
}

void Giovane6Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    synth.setParams (readParams());
    if (panicRequested.exchange (false)) synth.panic();
    if (lfoTriggerHeld.load()) synth.lfoTrigger();

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int done = 0;
    for (const auto meta : midi)
    {
        const int pos = juce::jlimit (0, n, meta.samplePosition);
        if (pos > done) { synth.render (L + done, R + done, pos - done); done = pos; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) synth.noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) synth.pitchBend ((m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) synth.sustain (true);
        else if (m.isSustainPedalOff()) synth.sustain (false);
        else if (m.isController() && m.getControllerNumber() == 1) synth.modWheel (m.getControllerValue() / 127.f);
        else if (m.isChannelPressure()) synth.pressure (m.getChannelPressureValue() / 127.f);
        else if (m.isAftertouch()) synth.polyPressure (m.getNoteNumber(), m.getAfterTouchValue() / 127.f);
        else if (m.isAllSoundOff() || m.isAllNotesOff()) synth.panic();
    }
    if (done < n) synth.render (L + done, R + done, n - done);
    lfoShown = synth.lfoValue();
    int mask = 0;
    const auto on = synth.voiceOn();
    for (int i = 0; i < Synth::maxVoices; ++i) if (on[(size_t) i]) mask |= 1 << i;
    voiceMask = mask;
}

void Giovane6Processor::setCurrentProgram (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    current = index;
    presets[(size_t) index].apply (params);
    currentName = presets[(size_t) index].name;
}

const juce::String Giovane6Processor::getProgramName (int index)
{
    return index >= 0 && index < (int) presets.size() ? presets[(size_t) index].name : juce::String();
}

void Giovane6Processor::replaceAll (const juce::ValueTree& t)
{
    params.replaceState (t.createCopy());
    // replaceState salta i parametri gia' uguali dopo l'arrotondamento: li riallinea uno per uno
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
            if (auto* v = params.getRawParameterValue (rp->paramID))
                rp->setValueNotifyingHost (rp->convertTo0to1 (v->load()));
}

bool Giovane6Processor::savePreset (const juce::File& f)
{
    auto xml = params.copyState().createXml();
    if (xml == nullptr) return false;
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return xml->writeTo (f);
}

bool Giovane6Processor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return false;
    replaceAll (juce::ValueTree::fromXml (*xml));
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return true;
}

void Giovane6Processor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("GIOVANE6");
    xml.addChildElement (params.copyState().createXml().release());
    xml.setAttribute ("program", current);
    xml.setAttribute ("name", currentName);
    copyXmlToBinary (xml, dest);
}

void Giovane6Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("GIOVANE6")) return;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    currentName = xml->getStringAttribute ("name", "INIT");
    if (auto* c = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*c));
}

juce::AudioProcessorEditor* Giovane6Processor::createEditor() { return new Giovane6Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Giovane6Processor(); }
