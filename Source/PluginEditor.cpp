#include "PluginEditor.h"
using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static const Colour cL = theme::acc, cR = theme::accSoft;

// Filas de la tabla, por el orden del panel de la R7. tap -1: Reverb Level; -2: Center Output del Gate
struct Row { int tap; const char* name; const char* info; };
static const std::vector<Row>& rows (int algorithm)
{
    using namespace hole;
    static const std::vector<Row> hall { { -1, "Reverb Level", "entrada a todo" }, { pre1, "Predelay 1", "a la cola" }, { pre2, "Predelay 2", "a la cola" }, { crossPre, "Cross Predelay", "a la cola (no cruza)" },
        { er1, "Early Ref. 1", "directo a la salida" }, { er2, "Early Ref. 2", "directo a la salida" }, { er2nd, "2nd Early Ref.", "pasa por Spread" }, { crossEr, "Cross Early Ref.", "desde el otro lado, directo" } };
    static const std::vector<Row> plate { { -1, "Reverb Level", "entrada a todo" }, { pre1, "Predelay 1", "por Spread, a la cola" }, { pre2, "Predelay 2", "por Spread, a la cola" }, { pre2nd, "2nd Predelay", "directo a la cola" },
        { crossPre, "Cross Predelay", "por Spread, a la cola" }, { crossPre2, "2nd Cross Pre.", "directo a la cola" }, { er1, "Early Ref. 1", "directo a la salida" }, { er2, "Early Ref. 2", "directo a la salida" },
        { er3, "Early Ref. 3", "directo a la salida" }, { er2nd, "2nd Early Ref.", "pasa por Spread" }, { crossEr, "Cross Early Ref.", "directo (no cruza)" } };
    static const std::vector<Row> gate { { -1, "Reverb Level", "entrada a todo" }, { pre1, "Predelay 1", "a la de su lado" }, { pre2, "Predelay 2", "a la de su lado" }, { crossPre, "Center Predelay", "a la del centro" },
        { -2, "Center Output", "salida del centro" }, { er1, "Early Ref.", "directo a la salida" } };
    return algorithm == algGate ? gate : algorithm == algPlate ? plate : hall;
}
static int rowStep (int algorithm) { return jmin (33, 264 / (int) rows (algorithm).size()); }

// ───────── mapa de ecos ─────────
void EchoMap::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::scope); g.fillRoundedRectangle (r, 8);
    const auto p = proc.current();
    float maxMs = 120;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) if (hole::tapExists (p.algorithm, t) && p.tap[t][s].level != 0) maxMs = jmax (maxMs, p.tap[t][s].words * p.timeScale * 0.025f * 1.15f);
    const bool gate = p.algorithm == hole::algGate;
    if (gate) for (int v = 0; v < 3; ++v) for (int s = 0; s < 2; ++s) for (int t : { (int) hole::pre1, (int) hole::pre2, (int) hole::crossPre })
        if ((v == 2) == (t == hole::crossPre) && (v == 2 || v == s) && p.tap[t][s].level != 0) maxMs = jmax (maxMs, (p.tap[t][s].words * p.timeScale + p.gate.voice[v].words) * 0.025f * 1.1f);
    maxMs = jmax (maxMs, 250.0f);
    auto a = r.reduced (16, 12); a.removeFromLeft (14);
    const float mid = a.getCentreY(), h = a.getHeight() * 0.5f - 12;
    auto X = [&] (float ms) { return a.getX() + a.getWidth() * ms / maxMs; };
    g.setFont (theme::font (11.0f));
    const float st = maxMs > 1200 ? 250.0f : maxMs > 500 ? 100.0f : 50.0f;
    for (float m = 0; m < maxMs; m += st)
    {
        g.setColour (theme::lineSoft); g.drawVerticalLine ((int) X (m), a.getY(), a.getBottom());
        g.setColour (theme::mute); g.drawText (String (roundToInt (m)) + " ms", Rectangle<float> (X (m) + 4, a.getBottom() - 12, 60, 14), Justification::left);
    }
    g.setColour (theme::line); g.drawHorizontalLine ((int) mid, a.getX(), a.getRight());
    // primeros ecos de la cola, en tenue
    std::array<std::vector<int>, 2> O; if (! gate) O = hole::Hall::firstEchoes (p.algorithm, p.size);
    const float aTail = p.muteTail ? 0.12f : 0.45f, aEarly = p.muteEarly ? 0.2f : 1.0f;      // lo silenciado se ve apagado
    float w[6] {}; if (! gate) hole::Hall::tapWeights (p.algorithm, p.time, w);
    for (int s = 0; s < 2; ++s)
    {
        const Colour c = s ? cR : cL; const float dir = s ? 1.0f : -1.0f;
        auto stem = [&] (float ms, float lev, float thick, Colour col) { if (std::abs (lev) < 0.002f || ms > maxMs) return; const float y = mid + dir * h * jlimit (0.04f, 1.0f, std::sqrt (std::abs (lev))); g.setColour (col); g.drawLine (X (ms), mid, X (ms), y, thick); };
        for (int t : { (int) hole::pre1, (int) hole::pre2, (int) hole::crossPre, (int) hole::pre2nd, (int) hole::crossPre2 }) if (hole::tapExists (p.algorithm, t))
            for (size_t k = 0; k < O[(size_t) s].size(); ++k) stem (p.tap[t][s].words * p.timeScale * 0.025f + (float) O[(size_t) s][k] * 0.025f, p.tap[t][s].level * w[k % 6], 1.5f, c.withAlpha (aTail));
        if (gate)
        {
            for (int from = 0; from < 2; ++from)          // el centro recibe de los dos lados
                for (auto& q : hole::Hall::gateEchoes (p, 2)) stem (p.tap[hole::crossPre][from].words * p.timeScale * 0.025f + (float) q.words * 0.025f, 0.5f * p.tap[hole::crossPre][from].level * p.gate.center[s] * q.gain, 1.5f, theme::ink.withAlpha (aTail));
            for (int t : { (int) hole::pre1, (int) hole::pre2 })
                for (auto& q : hole::Hall::gateEchoes (p, s)) stem (p.tap[t][s].words * p.timeScale * 0.025f + (float) q.words * 0.025f, 0.5f * p.tap[t][s].level * q.gain, 1.5f, c.withAlpha (aTail * 1.6f));
        }
        for (int t : { (int) hole::er1, (int) hole::er2, (int) hole::er3, (int) hole::er2nd, (int) hole::crossEr }) if (hole::tapExists (p.algorithm, t))
        {
            const auto& q = p.tap[t][s]; const float ms = q.words * p.timeScale * 0.025f;
            const Colour e = c.withAlpha (aEarly); stem (ms, q.level, 3.0f, e);
            if (q.level != 0 && ms <= maxMs) { const float y = mid + dir * h * jlimit (0.04f, 1.0f, std::sqrt (std::abs (q.level))); g.setColour (e); if (q.level > 0) g.fillEllipse (X (ms) - 4, y - 4, 8, 8); else { g.setColour (theme::scope); g.fillEllipse (X (ms) - 4, y - 4, 8, 8); g.setColour (e); g.drawEllipse (X (ms) - 4, y - 4, 8, 8, 2); } }
        }
        g.setColour (c); g.setFont (theme::font (13.0f, true)); g.drawText (s ? "R" : "L", Rectangle<float> (r.getX() + 10, s ? mid + 8 : mid - 26, 16, 18), Justification::centred);
    }
}

// ───────── mandos ─────────
Knob::Knob (HoleProcessor& p, const String& id, const String& t) : title (t), att (p.apvts, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 18);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); slider.setColour (Slider::textBoxTextColourId, theme::ink);
    auto* q = p.apvts.getParameter (id); slider.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
    slider.setTitle (t); slider.setName (id);
    addAndMakeVisible (slider);
}
void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (18)); }
void Knob::paint (Graphics& g) { g.setColour (theme::mute); g.setFont (theme::font (12.5f)); g.drawText (title, getLocalBounds().removeFromTop (18), Justification::centred); }

Number::Number (HoleProcessor& p, const String& id, Colour c) : col (c), att (p.apvts, id, *this)
{
    setSliderStyle (Slider::LinearBar); setName (id); setTitle (p.apvts.getParameter (id)->getName (64));
    setColour (Slider::textBoxTextColourId, theme::ink); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    auto* q = p.apvts.getParameter (id); setDoubleClickReturnValue (false, q->getDefaultValue());
    setVelocityBasedMode (true);
}
void Number::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::panel2); g.fillRoundedRectangle (r, 5);
    const bool bi = getMinimum() < 0; const float f = (float) valueToProportionOfLength (getValue());
    auto b = r.reduced (2); b = b.removeFromBottom (3);
    g.setColour (col.withAlpha (0.9f));
    if (bi) { const float c = b.getCentreX(), x = b.getX() + b.getWidth() * f; g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (c, x), b.getY(), jmax (c, x), b.getBottom())); }
    else g.fillRect (b.withWidth (b.getWidth() * f));
}

// ───────── ventana ─────────
HoleEditor::HoleEditor (HoleProcessor& p) : AudioProcessorEditor (p), proc (p), map (p)
{
    setLookAndFeel (&look);
    panel.draw = [this] (Graphics& g) { paintPanel (g); };
    panel.setSize (W, H); addAndMakeVisible (panel);
    panel.addAndMakeVisible (map);
    panel.addAndMakeVisible (presets); panel.addAndMakeVisible (sysexBtn); panel.addAndMakeVisible (link); panel.addAndMakeVisible (eqBtn); panel.addAndMakeVisible (note);
    presets.setTitle ("Preset"); note.setFont (theme::font (12.5f)); note.setColour (Label::textColourId, theme::mute);

    for (auto& k : { std::pair<const char*, const char*> { "time", "Reverb Time" }, { "size", "Size" }, { "spread", "Spread" }, { "scale", "Time Scale" }, { "high", "Rotate High" }, { "basshz", "Rotate Bass Freq" }, { "bassdb", "Rotate Bass Level" }, { "presence", "Presence" }, { "grel", "Release Form" } })
        panel.addAndMakeVisible (main.add (new Knob (proc, k.first, k.second)));
    for (auto& k : { std::pair<const char*, const char*> { "eqbh", "Bass Freq" }, { "eqbd", "Bass Level" }, { "eqmh", "PEQ Freq" }, { "eqmd", "PEQ Level" }, { "eqmq", "PEQ Q" }, { "eqth", "Treble Freq" }, { "eqtd", "Treble Level" } })
    { panel.addAndMakeVisible (eq.add (new Knob (proc, k.first, k.second))); panel.addChildComponent (pre.add (new Knob (proc, "pre" + String (k.first).substring (2), k.second))); }
    panel.addAndMakeVisible (out.add (new Knob (proc, "mix", "Mezcla"))); panel.addAndMakeVisible (out.add (new Knob (proc, "gain", "Salida")));

    // orden: fila, lado, tiempo/nivel
    nums.add (new Number (proc, "revl", cL)); nums.add (new Number (proc, "revr", cR));
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) nums.add (new Number (proc, HoleProcessor::tapId (t, s, k == 1), s ? cR : cL));
    nums.add (new Number (proc, "gol", cL)); nums.add (new Number (proc, "gor", cR));
    for (auto* n : nums) panel.addAndMakeVisible (n);
    for (int v = 0; v < 3; ++v)
    {
        const Colour c = v == 0 ? cL : v == 1 ? cR : theme::mute;
        gateNums.add (new Number (proc, HoleProcessor::gateId (v, 't'), c)); gateNums.add (new Number (proc, HoleProcessor::gateId (v, 'e'), c));
        auto* f = gateForm.add (new ComboBox()); f->addItemList ({ "Linear 1", "Linear 2", "Exp. 1", "Exp. 2" }, 1); f->setTitle ("Envelope Form"); f->setName (HoleProcessor::gateId (v, 'f'));
        gateAtt.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, HoleProcessor::gateId (v, 'f'), *f));
        auto* d = gateDir.add (new Pill ("Normal")); d->setName (HoleProcessor::gateId (v, 'd')); d->colour = c; d->onClick = [this, v] { flip (HoleProcessor::gateId (v, 'd')); };
        panel.addChildComponent (f); panel.addChildComponent (d);
    }
    for (auto* n : gateNums) panel.addChildComponent (n);
    for (auto* b : { &muteE, &muteT }) { b->colour = theme::accSoft; panel.addAndMakeVisible (b); }
    muteE.setName ("mutee"); muteT.setName ("mutet");
    muteE.onClick = [this] { flip ("mutee"); }; muteT.onClick = [this] { flip ("mutet"); };
    // Enlazar: al mover un lado se mueve el otro
    auto pair = [this] (int a, int b)
    {
        for (auto [x, y] : { std::pair<int, int> { a, b }, { b, a } })
            nums[x]->onValueChange = [this, x = x, y = y] { if (link.isOn() && ! linking && (nums[x]->isMouseButtonDown() || nums[x]->hasKeyboardFocus (true))) { linking = true; nums[y]->setValue (nums[x]->getValue(), sendNotificationSync); linking = false; } };
    };
    pair (0, 1); pair (2 + hole::numTaps * 4, 3 + hole::numTaps * 4); for (int t = 0; t < hole::numTaps; ++t) for (int k = 0; k < 2; ++k) pair (2 + t * 4 + k, 2 + t * 4 + 2 + k);
    link.setOn ((bool) proc.apvts.state.getProperty ("link", true));
    link.onClick = [this] { link.setOn (! link.isOn()); proc.apvts.state.setProperty ("link", link.isOn(), nullptr); };
    eqBtn.onClick = [this] { flip (showPre ? "pre" : "eq"); };
    for (auto* b : { &hallBtn, &roomBtn, &plateBtn, &gateBtn, &preTab, &postTab }) panel.addAndMakeVisible (b);
    auto alg = [this] (int n) { auto* q = proc.apvts.getParameter ("algo"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) n)); q->endChangeGesture(); };
    hallBtn.onClick = [alg] { alg (0); }; roomBtn.onClick = [alg] { alg (1); }; plateBtn.onClick = [alg] { alg (2); }; gateBtn.onClick = [alg] { alg (3); };
    auto tab = [this] (bool p) { showPre = p; for (auto* k : eq) k->setVisible (! p); for (auto* k : pre) k->setVisible (p); };
    preTab.onClick = [tab] { tab (true); }; postTab.onClick = [tab] { tab (false); };
    sysexBtn.onClick = [this] { openSysex(); };
    presets.onChange = [this]
    {
        const int i = presets.getSelectedId(); if (i <= 0) return;
        const auto& q = i >= 1000 ? proc.imported[(size_t) (i - 1000)] : proc.factory[(size_t) (i - 1)];
        proc.applyPreset (q); shown = q.name;
        note.setText (q.otherEffects ? u8 ("En la R7 lleva además un efecto que The Hole aún no tiene.") : String(), dontSendNotification); noteTicks = 300;
    };
    proc.restoreSysex(); fillPresets();

    const int b = 12; int y = 64;
    map.setBounds (b, y, W - 2 * b, 178);
    presets.setBounds (418, 18, 262, 30); sysexBtn.setBounds (688, 18, 112, 30); note.setBounds (806, 18, W - 816, 30);
    link.setBounds (470, 254, 130, 26); muteE.setBounds (312, 254, 150, 26); muteT.setBounds (1012, 254, 124, 26);
    arrange();
    hallBtn.setBounds (172, 18, 56, 30); roomBtn.setBounds (232, 18, 56, 30); plateBtn.setBounds (292, 18, 56, 30); gateBtn.setBounds (352, 18, 56, 30);
    eqBtn.setBounds (24, 590, 80, 30); preTab.setBounds (24, 630, 80, 28); postTab.setBounds (24, 664, 80, 28);
    for (int i = 0; i < eq.size(); ++i) for (auto* k : { eq[i], pre[i] }) k->setBounds (112 + i * 109, 590, 106, 116);
    for (int i = 0; i < 2; ++i) out[i]->setBounds (904 + i * 120, 590, 116, 116);

    setResizable (true, true); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2); getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H); startTimerHz (30);
}
HoleEditor::~HoleEditor() { setLookAndFeel (nullptr); }

void HoleEditor::arrange()
{
    const int a = roundToInt (proc.apvts.getRawParameterValue ("algo")->load()); if (a == shownAlgo) return;
    shownAlgo = a; const int step = rowStep (a), h = step - (step > 28 ? 5 : 2);
    const bool gate = a == hole::algGate; const int co = 2 + hole::numTaps * 4;
    for (int i = 2; i < co; ++i) nums[i]->setVisible (hole::tapExists (a, (i - 2) / 4));
    for (int s = 0; s < 2; ++s) nums[co + s]->setVisible (gate);
    int y = 306;
    for (auto& r : rows (a))
    {
        for (int s = 0; s < 2; ++s)
        {
            const int x = 250 + s * 178;
            if (r.tap < 0) nums[r.tap == -1 ? s : co + s]->setBounds (x + 88, y, 80, h);
            else for (int k = 0; k < 2; ++k) nums[2 + r.tap * 4 + s * 2 + k]->setBounds (x + k * 88, y, k ? 80 : 84, h);
        }
        y += step;
    }
    // mandos de la cola: cada tipo, los que tiene en la R7
    static const StringArray inGate { "size", "spread", "grel", "presence", "scale" };
    for (int i = 0; i < main.size(); ++i)
    {
        const String id = main[i]->slider.getName(); const int g = inGate.indexOf (id);
        main[i]->setVisible (gate ? g >= 0 : id != "grel" && ! (a == hole::algPlate && id.startsWith ("bass")));
        if (gate && g >= 0) main[i]->setBounds (638 + g * 101, 432, 98, 126);
        else main[i]->setBounds (640 + (i % 4) * 126, 290 + (i / 4) * 138, 122, 126);
    }
    for (int v = 0; v < 3; ++v)
    {
        const int x = 762 + v * 128;
        gateNums[v * 2]->setBounds (x, 306, 120, 25); gateForm[v]->setBounds (x, 336, 120, 25); gateDir[v]->setBounds (x, 366, 120, 25); gateNums[v * 2 + 1]->setBounds (x, 396, 120, 25);
        for (Component* c : { (Component*) gateNums[v * 2], (Component*) gateForm[v], (Component*) gateDir[v], (Component*) gateNums[v * 2 + 1] }) c->setVisible (gate);
    }
    panel.repaint();
}

void HoleEditor::flip (const String& id) { auto* q = proc.apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }

void HoleEditor::fillPresets()
{
    presets.clear (dontSendNotification);
    presets.addSectionHeading (u8 ("R7 · Halls medidos"));
    for (size_t i = 0; i < proc.factory.size(); ++i) presets.addItem (proc.factory[i].name, (int) i + 1);
    if (! proc.imported.empty())
    {
        presets.addSectionHeading (proc.importedFrom);
        for (size_t i = 0; i < proc.imported.size(); ++i) { presets.addItem (String ((int) i + 1).paddedLeft ('0', proc.imported.size() > 99 ? 3 : 2) + "  " + proc.imported[i].name, 1000 + (int) i); presets.setItemEnabled (1000 + (int) i, proc.imported[i].usable); }
    }
    shown = proc.presetName; presets.setText (shown, dontSendNotification);
}

void HoleEditor::openSysex()
{
    chooser = std::make_unique<FileChooser> (u8 ("Elige un volcado de la Sony DPS-R7"), File::getSpecialLocation (File::userDocumentsDirectory), "*.syx;*.SYX");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c)
    {
        const auto f = c.getResult(); if (f == File()) return;
        String m;
        if (proc.loadSysex (f, m) && f.getParentDirectory() != HoleProcessor::sysexFolder())
        {
            const auto d = HoleProcessor::sysexFolder(); d.createDirectory(); const auto t = d.getChildFile (f.getFileName());
            if (f.copyFileTo (t)) t.setLastModificationTime (Time::getCurrentTime());
        }
        fillPresets(); note.setText (m, dontSendNotification); noteTicks = 360;
    });
}

void HoleEditor::timerCallback()
{
    map.repaint();
    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    const bool eOn = raw ("eq"), pOn = raw ("pre"); arrange();
    eqBtn.setOn (showPre ? pOn : eOn); hallBtn.setOn (shownAlgo == hole::algHall); roomBtn.setOn (shownAlgo == hole::algRoom); plateBtn.setOn (shownAlgo == hole::algPlate); gateBtn.setOn (shownAlgo == hole::algGate);
    muteE.setOn (raw ("mutee")); muteT.setOn (raw ("mutet"));
    for (int v = 0; v < 3; ++v) { const bool r = proc.apvts.getRawParameterValue (HoleProcessor::gateId (v, 'd'))->load() > 0.5f; gateDir[v]->setOn (r); gateDir[v]->setButtonText (r ? u8 ("Al revés") : String ("Normal")); }
    preTab.setOn (showPre); postTab.setOn (! showPre);
    preTab.dot = postTab.dot = true; preTab.dotOn = pOn; postTab.dotOn = eOn;
    for (auto* k : eq) k->setAlpha (eOn ? 1.0f : 0.4f);
    for (auto* k : pre) k->setAlpha (pOn ? 1.0f : 0.4f);
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) nums[2 + t * 4 + s * 2]->setAlpha (nums[3 + t * 4 + s * 2]->getValue() != 0 ? 1.0f : 0.45f);   // sin nivel, el tiempo no cuenta
    if (proc.presetName != shown) { shown = proc.presetName; presets.setText (shown, dontSendNotification); }
    if (noteTicks > 0 && --noteTicks == 0) note.setText ({}, dontSendNotification);
}

void HoleEditor::paint (Graphics& g) { g.fillAll (theme::bg); }
void HoleEditor::paintPanel (Graphics& g)
{
    g.fillAll (theme::bg);
    g.setColour (theme::inkStrong); g.setFont (theme::title (34.0f)); g.drawText ("The Hole", 20, 10, 170, 44, Justification::centredLeft);
    auto card = [&] (int x, int y, int w, int h) { g.setColour (theme::panel); g.fillRoundedRectangle ((float) x, (float) y, (float) w, (float) h, 8); };
    card (12, 250, 606, 322); card (626, 250, W - 638, 322); card (12, 580, 876, 132); card (896, 580, W - 908, 132);
    g.setFont (theme::font (14.0f, true)); g.setColour (theme::ink);
    g.drawText ("Ecos", 24, 254, 200, 26, Justification::centredLeft); g.drawText (shownAlgo == hole::algGate ? "Gate" : "Cola", 640, 254, 200, 26, Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    for (int s = 0; s < 2; ++s)
    {
        g.setColour (s ? cR : cL); g.drawText (String (s ? "R" : "L") + "  tiempo", 250 + s * 178, 284, 84, 18, Justification::centred); g.drawText ("nivel", 338 + s * 178, 284, 80, 18, Justification::centred);
    }
    if (shownAlgo == hole::algGate)
    {
        const char* h[3] { "L", "R", "Centro" }; const char* n[4] { "Gate Time", "Envelope Form", u8"Dirección", "Envelope Time" };
        for (int v = 0; v < 3; ++v) { g.setColour (v == 0 ? cL : v == 1 ? cR : theme::mute); g.drawText (h[v], 762 + v * 128, 284, 120, 18, Justification::centred); }
        g.setColour (theme::ink); g.setFont (theme::font (13.0f)); for (int i = 0; i < 4; ++i) g.drawText (u8 (n[i]), 640, 306 + i * 30, 118, 25, Justification::centredLeft);
    }
    const int step = rowStep (shownAlgo), rh = step - (step > 28 ? 5 : 2); int y = 306 - step;
    for (auto& r : rows (shownAlgo))
    {
        y += step;
        g.setColour (theme::ink); g.setFont (theme::font (13.0f)); g.drawText (r.name, 24, y, 110, rh, Justification::centredLeft);
        g.setColour (theme::mute); g.setFont (theme::font (11.0f)); g.drawText (r.info, 126, y, 122, rh, Justification::centredLeft);
    }
}
void HoleEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / W)); }
