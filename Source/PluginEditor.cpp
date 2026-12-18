#include "PluginEditor.h"
using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static const Colour cL = theme::acc, cR = theme::accSoft;

static const char* const rowName[8] { "Reverb Level", "Predelay 1", "Predelay 2", "Cross Predelay", "Early Ref. 1", "Early Ref. 2", "2nd Early Ref.", "Cross Early Ref." };
static const char* const rowInfo[8] { "entrada a todo", "a la cola", "a la cola", "a la cola (no cruza)", "directo a la salida", "directo a la salida", "pasa por Spread", "desde el otro lado, directo" };

// ───────── mapa de ecos ─────────
void EchoMap::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::scope); g.fillRoundedRectangle (r, 8);
    const auto p = proc.current();
    float maxMs = 120;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) if (p.tap[t][s].level != 0) maxMs = jmax (maxMs, p.tap[t][s].words * p.timeScale * 0.025f * 1.15f);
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
    const auto O = hole::Hall::firstEchoes (p.algorithm, p.size);
    float w[6]; hole::Hall::tapWeights (p.algorithm, p.time, w);
    for (int s = 0; s < 2; ++s)
    {
        const Colour c = s ? cR : cL; const float dir = s ? 1.0f : -1.0f;
        auto stem = [&] (float ms, float lev, float thick, Colour col) { if (std::abs (lev) < 0.002f || ms > maxMs) return; const float y = mid + dir * h * jlimit (0.04f, 1.0f, std::sqrt (std::abs (lev))); g.setColour (col); g.drawLine (X (ms), mid, X (ms), y, thick); };
        for (int t : { (int) hole::pre1, (int) hole::pre2, (int) hole::crossPre })
            for (int k = 0; k < 12; ++k) stem (p.tap[t][s].words * p.timeScale * 0.025f + (float) O[(size_t) s][(size_t) k] * 0.025f, p.tap[t][s].level * w[k % 6], 1.5f, c.withAlpha (0.45f));
        for (int t : { (int) hole::er1, (int) hole::er2, (int) hole::er2nd, (int) hole::crossEr })
        {
            const auto& q = p.tap[t][s]; const float ms = q.words * p.timeScale * 0.025f;
            stem (ms, q.level, 3.0f, c);
            if (q.level != 0 && ms <= maxMs) { const float y = mid + dir * h * jlimit (0.04f, 1.0f, std::sqrt (std::abs (q.level))); g.setColour (c); if (q.level > 0) g.fillEllipse (X (ms) - 4, y - 4, 8, 8); else { g.setColour (theme::scope); g.fillEllipse (X (ms) - 4, y - 4, 8, 8); g.setColour (c); g.drawEllipse (X (ms) - 4, y - 4, 8, 8, 2); } }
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

    for (auto& k : { std::pair<const char*, const char*> { "time", "Reverb Time" }, { "size", "Size" }, { "spread", "Spread" }, { "scale", "Time Scale" }, { "high", "Rotate High" }, { "basshz", "Rotate Bass Freq" }, { "bassdb", "Rotate Bass Level" }, { "presence", "Presence" } })
        panel.addAndMakeVisible (main.add (new Knob (proc, k.first, k.second)));
    for (auto& k : { std::pair<const char*, const char*> { "eqbh", "Bass Freq" }, { "eqbd", "Bass Level" }, { "eqmh", "PEQ Freq" }, { "eqmd", "PEQ Level" }, { "eqmq", "PEQ Q" }, { "eqth", "Treble Freq" }, { "eqtd", "Treble Level" } })
    { panel.addAndMakeVisible (eq.add (new Knob (proc, k.first, k.second))); panel.addChildComponent (pre.add (new Knob (proc, "pre" + String (k.first).substring (2), k.second))); }
    panel.addAndMakeVisible (out.add (new Knob (proc, "mix", "Mezcla"))); panel.addAndMakeVisible (out.add (new Knob (proc, "gain", "Salida")));

    // orden: fila, lado, tiempo/nivel
    nums.add (new Number (proc, "revl", cL)); nums.add (new Number (proc, "revr", cR));
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) nums.add (new Number (proc, HoleProcessor::tapId (t, s, k == 1), s ? cR : cL));
    for (auto* n : nums) panel.addAndMakeVisible (n);
    // Enlazar: al mover un lado se mueve el otro
    auto pair = [this] (int a, int b)
    {
        for (auto [x, y] : { std::pair<int, int> { a, b }, { b, a } })
            nums[x]->onValueChange = [this, x = x, y = y] { if (link.isOn() && ! linking && (nums[x]->isMouseButtonDown() || nums[x]->hasKeyboardFocus (true))) { linking = true; nums[y]->setValue (nums[x]->getValue(), sendNotificationSync); linking = false; } };
    };
    pair (0, 1); for (int t = 0; t < hole::numTaps; ++t) for (int k = 0; k < 2; ++k) pair (2 + t * 4 + k, 2 + t * 4 + 2 + k);
    link.setOn ((bool) proc.apvts.state.getProperty ("link", true));
    link.onClick = [this] { link.setOn (! link.isOn()); proc.apvts.state.setProperty ("link", link.isOn(), nullptr); };
eqBtn.onClick = [this] { flip (showPre ? "pre" : "eq"); };
    for (auto* b : { &hallBtn, &roomBtn, &preTab, &postTab }) panel.addAndMakeVisible (b);
    auto alg = [this] (int n) { auto* q = proc.apvts.getParameter ("algo"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) n)); q->endChangeGesture(); };
    hallBtn.onClick = [alg] { alg (0); }; roomBtn.onClick = [alg] { alg (1); };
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
    presets.setBounds (330, 18, 300, 30); sysexBtn.setBounds (640, 18, 120, 30); note.setBounds (770, 18, W - 782, 30);
    link.setBounds (470, 254, 130, 26);
    const int tx = 250, rowH = 30, ty = 306;
    for (int r0 = 0; r0 < 8; ++r0) for (int s = 0; s < 2; ++s)
    {
        const int x = tx + s * 178, yy = ty + r0 * (rowH + 3);
        if (r0 == 0) nums[s]->setBounds (x + 88, yy, 80, rowH - 2);
        else for (int k = 0; k < 2; ++k) nums[2 + (r0 - 1) * 4 + s * 2 + k]->setBounds (x + k * 88, yy, k ? 80 : 84, rowH - 2);
    }
    for (int i = 0; i < main.size(); ++i) main[i]->setBounds (640 + (i % 4) * 126, 290 + (i / 4) * 138, 122, 126);
    hallBtn.setBounds (172, 18, 66, 30); roomBtn.setBounds (242, 18, 66, 30);
    eqBtn.setBounds (24, 590, 80, 30); preTab.setBounds (24, 630, 80, 28); postTab.setBounds (24, 664, 80, 28);
    for (int i = 0; i < eq.size(); ++i) for (auto* k : { eq[i], pre[i] }) k->setBounds (112 + i * 109, 590, 106, 116);
    for (int i = 0; i < 2; ++i) out[i]->setBounds (904 + i * 120, 590, 116, 116);

    setResizable (true, true); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2); getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H); startTimerHz (30);
}
HoleEditor::~HoleEditor() { setLookAndFeel (nullptr); }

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
    const bool eOn = raw ("eq"), pOn = raw ("pre"), room = raw ("algo");
    eqBtn.setOn (showPre ? pOn : eOn); hallBtn.setOn (! room); roomBtn.setOn (room); preTab.setOn (showPre); postTab.setOn (! showPre);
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
    g.drawText ("Ecos", 24, 254, 200, 26, Justification::centredLeft); g.drawText ("Cola", 640, 254, 200, 26, Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    for (int s = 0; s < 2; ++s)
    {
        g.setColour (s ? cR : cL); g.drawText (String (s ? "R" : "L") + "  tiempo", 250 + s * 178, 284, 84, 18, Justification::centred); g.drawText ("nivel", 338 + s * 178, 284, 80, 18, Justification::centred);
    }
    for (int r = 0; r < 8; ++r)
    {
        const int y = 306 + r * 33;
        g.setColour (theme::ink); g.setFont (theme::font (13.0f)); g.drawText (rowName[r], 24, y, 110, 28, Justification::centredLeft);
        g.setColour (theme::mute); g.setFont (theme::font (11.0f)); g.drawText (rowInfo[r], 120, y, 128, 28, Justification::centredLeft);
    }
}
void HoleEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / W)); }
