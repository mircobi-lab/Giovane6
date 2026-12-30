#include "PluginEditor.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;
using namespace giovane6;

namespace
{
constexpr int W = 1440, H = 784;
constexpr int faderW = 54;
}

Giovane6Editor::Fader& Giovane6Editor::fader (const char* id, const char* label)
{
    auto* f = faders.add (new Fader());
    f->label = label;
    f->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 44, 15);
    addAndMakeVisible (f->s);
    f->a = std::make_unique<APVTS::SliderAttachment> (proc.params, id, f->s);
    return *f;
}

Giovane6Editor::Toggle& Giovane6Editor::toggle (const char* id, const char* text, const char* led)
{
    auto* t = toggles.add (new Toggle());
    t->b.setButtonText (text);
    t->b.setClickingTogglesState (true);
    t->b.getProperties().set ("ledColour", led);
    addAndMakeVisible (t->b);
    t->a = std::make_unique<APVTS::ButtonAttachment> (proc.params, id, t->b);
    return *t;
}

Giovane6Editor::Choice& Giovane6Editor::choice (const char* id, const char* label)
{
    auto* c = choices.add (new Choice());
    c->label = label;
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id)))
        c->c.addItemList (p->choices, 1);
    addAndMakeVisible (c->c);
    c->a = std::make_unique<APVTS::ComboBoxAttachment> (proc.params, id, c->c);
    return *c;
}

Giovane6Editor::Giovane6Editor (Giovane6Processor& p)
    : AudioProcessorEditor (p), proc (p), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0 && id - 1 != proc.getCurrentProgram()) { proc.setCurrentProgram (id - 1); repaint(); } };
    for (auto* b : { &prevButton, &nextButton, &loadButton, &saveButton, &panicButton }) addAndMakeVisible (*b);
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); refreshPresets(); repaint(); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); refreshPresets(); repaint(); };
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this] { proc.requestPanic(); proc.keyboardState.allNotesOff (0); panicFlash = 15; };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Salva suono Giovane6", presetFolder().getChildFile (proc.currentName.toLowerCase() + ".g6"), "*.g6");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        { if (fc.getResult() != juce::File()) proc.savePreset (fc.getResult().withFileExtension ("g6")); repaint(); });
    };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica suono Giovane6", presetFolder(), "*.g6");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        { if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult()); repaint(); });
    };

    // sezioni da sinistra a destra, come sul pannello
    sections.push_back ({ "ARPEGGIO", {}, { &fader ("arprate", "RATE") },
                          { &toggle ("arpon", "ON").b, &toggle ("hold", "HOLD", "ffffb020").b, &toggle ("arpsync", "SYNC", "ffffb020").b,
                            &choice ("arpmode", "MODE").c, &choice ("arprange", "RANGE").c, &choice ("arpdiv", "DIV").c } });
    lfoTrig.onStateChange = [this] { proc.lfoTriggerHeld = lfoTrig.isDown(); };
    addAndMakeVisible (lfoTrig);
    sections.push_back ({ "LFO", {}, { &fader ("lforate", "RATE"), &fader ("lfodelay", "DELAY") }, { &choice ("lfomode", "TRIG").c, &lfoTrig } });
    sections.push_back ({ "DCO", {}, { &fader ("dcolfo", "LFO"), &fader ("pwm", "PWM"), &fader ("sub", "SUB"), &fader ("noise", "NOISE") },
                          { &choice ("range", "RANGE").c, &choice ("pwmmode", "PWM MODE").c, &toggle ("pulse", "PULSE").b, &toggle ("saw", "SAW").b } });
    sections.push_back ({ "HPF", {}, { &fader ("hpf", "FREQ") }, {} });
    sections.push_back ({ "VCF", {}, { &fader ("cutoff", "FREQ"), &fader ("res", "RES"), &fader ("envamt", "ENV"), &fader ("vcflfo", "LFO"), &fader ("kybd", "KYBD") },
                          { &toggle ("envinv", "ENV -", "ffffb020").b } });
    sections.push_back ({ "VCA", {}, { &fader ("vcalevel", "LEVEL") }, { &toggle ("vcagate", "GATE", "ffffb020").b } });
    sections.push_back ({ "ENV", {}, { &fader ("attack", "A"), &fader ("decay", "D"), &fader ("sustain", "S"), &fader ("release", "R") }, {} });
    for (auto* b : { &chorusI, &chorusII })
    {
        b->setClickingTogglesState (true);
        b->getProperties().set ("ledColour", "ff3d8bff");
        addAndMakeVisible (*b);
        b->onClick = [this]
        {
            const int v = (chorusI.getToggleState() ? 1 : 0) + (chorusII.getToggleState() ? 2 : 0);
            if (auto* par = proc.params.getParameter ("chorus")) par->setValueNotifyingHost (par->convertTo0to1 ((float) v));
        };
    }
    sections.push_back ({ "CHORUS", {}, { &fader ("chnoise", "NOISE") }, { &chorusI, &chorusII } });

    // controlli di esecuzione e aggiunte, in alto
    auto knob = [this] (const char* id, const char* label)
    {
        auto* k = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 44, 15);
        addAndMakeVisible (k);
        knobA.add (new APVTS::SliderAttachment (proc.params, id, *k));
        knobLabels.add (label);
    };
    knob ("volume", "VOLUME"); knob ("benddco", "BEND DCO"); knob ("bendvcf", "BEND VCF"); knob ("wheel", "MOD WHEEL");
    knob ("velvcf", "VEL VCF"); knob ("velvca", "VEL VCA"); knob ("analog", "ANALOG");
    octaveChoice = &choice ("octave", "OTTAVA");
    voicesChoice = &choice ("voices", "VOCI");

    // riga P8: il carattere a VCO e le aggiunte della 0.2 (i nomi dei parametri sono in PluginProcessor.cpp)
    p8From = knobs.size();
    knob ("detune", "DETUNE"); knob ("glide", "GLIDE"); knob ("lfovca", "LFO > VCA"); knob ("touchvcf", "TOUCH VCF");
    knob ("pwmrate", "PWM RATE"); knob ("fxamount", "SPEED/INT"); knob ("fxwidth", "WIDTH");
    p8Choices = { &choice ("model", "CARATTERE"), &choice ("vmode", "MODO VOCI"), &choice ("suboct", "SUB"), &choice ("lfowave", "ONDA LFO"), &choice ("fx", "EFFETTO BBD") };
    p8Toggle = &toggle ("pwmfree", "PWM GEN").b;

    keyboard.setAvailableRange (24, 96);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, C::ledGreen.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, C::ledBlue.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    refreshPresets();
    setSize (W, H);
    startTimerHz (25);
}

Giovane6Editor::~Giovane6Editor() { setLookAndFeel (nullptr); }

void Giovane6Editor::refreshPresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("MBSTUDIO91");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        if (proc.getProgramName (i) == "P8 BASE") presetBox.addSectionHeading ("BANCO P8");
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + proc.getProgramName (i), i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void Giovane6Editor::timerCallback()
{
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresets();
    const int ch = juce::roundToInt (proc.params.getRawParameterValue ("chorus")->load());
    chorusI.setToggleState ((ch & 1) != 0, juce::dontSendNotification);
    chorusII.setToggleState ((ch & 2) != 0, juce::dontSendNotification);
    if (panicFlash > 0) { --panicFlash; panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification); }
    const int m = proc.voiceMask.load();
    if (m != lastMask) { lastMask = m; repaint (ledArea); }
    repaint (sections[1].area.withHeight (30));      // LED dell'LFO
}

void Giovane6Editor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    header = r.removeFromTop (54);
    {
        auto h = header;
        panicButton.setBounds (h.removeFromRight (80).withSizeKeepingCentre (80, 28)); h.removeFromRight (12);
        saveButton.setBounds (h.removeFromRight (76).withSizeKeepingCentre (76, 28)); h.removeFromRight (6);
        loadButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28)); h.removeFromRight (12);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        presetBox.setBounds (h.removeFromRight (300).withSizeKeepingCentre (300, 28));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        ledArea = h.withTrimmedLeft (390).removeFromLeft (260);
    }
    r.removeFromTop (8);
    keyboard.setBounds (r.removeFromBottom (86));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 43.f);     // 43 tasti bianchi da DO1 a DO7
    r.removeFromBottom (10);

    controlsArea = r.removeFromTop (106);
    {
        auto a = controlsArea.withTrimmedTop (26);
        for (int i = 0; i < p8From; ++i) knobs[i]->setBounds (a.removeFromLeft (86).withTrimmedTop (14).reduced (8, 0));
        a.removeFromLeft (16);
        auto col = a.removeFromLeft (110);
        octaveChoice->c.setBounds (col.withTrimmedTop (18).removeFromTop (26));
        a.removeFromLeft (14);
        col = a.removeFromLeft (80);
        voicesChoice->c.setBounds (col.withTrimmedTop (18).removeFromTop (26));
    }
    r.removeFromTop (6);
    p8Area = r.removeFromTop (102);
    {
        auto a = p8Area.withTrimmedTop (24);
        auto combo = [&] (int i, int w) { p8Choices[(size_t) i]->c.setBounds (a.removeFromLeft (w).withTrimmedTop (18).removeFromTop (26)); a.removeFromLeft (12); };
        auto kn = [&] (int i) { knobs[p8From + i]->setBounds (a.removeFromLeft (86).withTrimmedTop (14).reduced (8, 0)); };
        combo (0, 104); combo (1, 104); kn (0); kn (1); a.removeFromLeft (12);
        combo (2, 84); combo (3, 100); kn (2); kn (3); a.removeFromLeft (12);
        p8Toggle->setBounds (a.removeFromLeft (92).withTrimmedTop (18).removeFromTop (26)); kn (4); a.removeFromLeft (12);
        combo (4, 118); kn (5); kn (6);
    }
    r.removeFromTop (8);

    // larghezze delle sezioni: quanto serve ai cursori e ai tasti
    const int widths[] = { 210, 130, 230, 66, 280, 86, 226, 110 };
    int x = r.getX();
    for (size_t i = 0; i < sections.size(); ++i)
    {
        auto& s = sections[i];
        s.area = { x, r.getY(), widths[i], r.getHeight() };
        x += widths[i] + 10;
        auto a = s.area.withTrimmedTop (28);
        // tasti e selettori in alto, in righe da tre (due per le sezioni strette)
        const int perRow = s.area.getWidth() >= 200 ? 3 : (s.area.getWidth() >= 120 ? 2 : 1);
        // tutti i cursori partono alla stessa altezza: sopra c'e' spazio per due righe di tasti
        auto topA = a.removeFromTop (2 * 32);
        if (! s.top.empty())
        {
            const int cw = topA.getWidth() / perRow;
            for (size_t k = 0; k < s.top.size(); ++k)
                s.top[k]->setBounds (topA.getX() + (int) (k % (size_t) perRow) * cw + 2, topA.getY() + (int) (k / (size_t) perRow) * 32, cw - 4, 26);
        }
        a.removeFromTop (6);
        a.removeFromTop (16);    // spazio per le scritte sopra i cursori
        auto fa = s.faders.size() == 1 && s.area.getWidth() > 100 ? a.withSizeKeepingCentre (faderW, a.getHeight()) : a;
        if (s.faders.size() == 1 && s.title == "ARPEGGIO") fa = a.removeFromRight (faderW + 10).withSizeKeepingCentre (faderW, a.getHeight());
        const int fw = fa.getWidth() / juce::jmax (1, (int) s.faders.size());
        for (auto* f : s.faders) f->s.setBounds (fa.removeFromLeft (fw).withSizeKeepingCentre (juce::jmin (fw, faderW), fa.getHeight()));
    }
}

void Giovane6Editor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    // livrea: linea in alto che ricorda lo strumento originale (arancio, giallo e bianco dei tasti della Juno-6)
    {
        struct Part { juce::Colour c; float weight; };
        const Part parts[] = { { juce::Colour (0xffe8702a), 1.f }, { juce::Colour (0xfff0c419), 1.f }, { juce::Colour (0xffece9df), 1.f } };
        const float w = (float) getWidth(), h = 4.f;
        float total = 0.f, x = 0.f;
        for (const auto& pt : parts) total += pt.weight;
        for (const auto& pt : parts) { const float pw = w * pt.weight / total; g.setColour (pt.c); g.fillRect (x, 0.f, pw + 1.f, h); x += pw; }
        g.setColour (juce::Colours::black.withAlpha (.6f)); g.fillRect (0.f, h, w, 1.f);
    }
    ui::paintBrand (g, header.toFloat().removeFromLeft (320).withSizeKeepingCentre (320, 36), "GIOVANE6");
    ui::paintPrinted (g, juce::Rectangle<float> ((float) presetBox.getX(), (float) presetBox.getBottom() + 1.f, (float) presetBox.getWidth(), 12.f), proc.currentName, 10.f);

    // LED delle voci
    {
        const int nv = juce::roundToInt (proc.params.getRawParameterValue ("voices")->load()) == 1 ? 12 : juce::roundToInt (proc.params.getRawParameterValue ("voices")->load()) == 2 ? 8 : 6;
        auto a = ledArea.toFloat().withSizeKeepingCentre ((float) ledArea.getWidth(), 34.f);
        ui::paintPrinted (g, a.removeFromTop (12.f), "VOCI", 10.f, juce::Justification::left);
        for (int i = 0; i < nv; ++i)
            ui::paintLed (g, { a.getX() + 7.f + i * 20.f, a.getCentreY() + 2.f }, 4.5f, C::ledGreen, (lastMask >> i) & 1 ? 1.f : 0.f);
    }

    auto chip = [&] (juce::Rectangle<int> a, const juce::String& title)
    {
        auto f = a.toFloat();
        ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
        ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, 12.f + (float) title.length() * 7.4f, 15.f), title);
    };
    chip (controlsArea, "ESECUZIONE");
    chip (p8Area, "VCO P8 / 2044 / BBD");
    for (int i = 0; i < knobs.size(); ++i)
    {
        auto b = knobs[i]->getBounds().toFloat();
        ui::paintPrinted (g, b.withY (b.getY() - 15.f).withHeight (13.f).expanded (12.f, 0.f), knobLabels[i], 11.f);
    }
    for (auto* c : { octaveChoice, voicesChoice })
    {
        auto b = c->c.getBounds().toFloat();
        ui::paintPrinted (g, b.withY (b.getY() - 16.f).withHeight (13.f), c->label, 11.f, juce::Justification::left);
    }

    for (auto* c : p8Choices)
    {
        auto b = c->c.getBounds().toFloat();
        ui::paintPrinted (g, b.withY (b.getY() - 16.f).withHeight (13.f), c->label, 11.f, juce::Justification::left);
    }

    for (auto& s : sections)
    {
        chip (s.area, s.title);
        for (auto* f : s.faders)
        {
            auto b = f->s.getBounds().toFloat();
            ui::paintPrinted (g, b.withY (b.getY() - 15.f).withHeight (13.f).expanded (10.f, 0.f), f->label, 11.f);
        }
    }
    // LED dell'LFO, accanto al titolo
    {
        const float v = proc.lfoShown.load();
        auto a = sections[1].area.toFloat();
        ui::paintLed (g, { a.getRight() - 10.f, a.getY() + 12.f }, 4.f, C::ledRed, juce::jlimit (0.f, 1.f, 0.5f + 0.5f * v));
    }
    ui::paintLogo (g, getLocalBounds().toFloat().removeFromBottom (10.f).removeFromRight (120.f), false, ui::Imprint::debossed, juce::Justification::right);
}
