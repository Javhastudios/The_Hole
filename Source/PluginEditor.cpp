#include "PluginEditor.h"
using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static const Colour cL = theme::acc, cR = theme::accSoft;

// Filas de la tabla, por el orden del panel del hardware. tap -1: Reverb Level; -2: Center Output del Gate; -3 y -4, de Early Reflection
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
    static const std::vector<Row> early { { -1, "Reverb Level", "entrada a todo" }, { pre1, "Predelay", "antes de los ecos" }, { -3, "CH1 a CH2", "de la izquierda a R" }, { -4, "Direct Level", "sonido sin reverb" } };
    static const std::vector<Row> none;
    return algorithm == algDual || algorithm == algSpring ? none : algorithm == algEarly ? early : algorithm == algGate ? gate : algorithm == algPlate ? plate : hall;
}
static int rowStep (int algorithm) { return jmin (33, 264 / jmax (1, (int) rows (algorithm).size())); }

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
    const bool simple = p.algorithm >= hole::algEarly;
    struct Mark { float ms, level; bool tail, second; }; std::vector<Mark> marks[2];
    if (p.algorithm == hole::algEarly)
        for (int s = 0; s < 2; ++s) for (auto& e : p.early) if (e[s].level != 0) marks[s].push_back ({ (p.tap[hole::pre1][s].words + e[s].words) * p.timeScale * 0.025f, p.tap[hole::pre1][s].level * e[s].level, false, false });
    if (p.algorithm == hole::algDual)
        for (int s = 0; s < 2; ++s) for (int i = 0; i < 2; ++i) for (auto& e : hole::MonoSlot::echoes (p.dual.slot[i], s)) marks[s].push_back ({ e.words * 0.025f, e.gain * (i == 0 ? p.dual.out1[s] : 1.0f), e.tail, i == 1 });
    if (p.algorithm == hole::algSpring)
        for (int s = 0; s < 2; ++s) { bool first = true; for (auto [ms, lev] : hole::Spring::echoes (s, p.spring.time)) { marks[s].push_back ({ ms, lev, ! first, false }); first = false; } }
    if (simple) { maxMs = 120; for (auto& m : marks) for (auto& e : m) if (std::abs (e.level) > 0.03f) maxMs = jmax (maxMs, e.ms * 1.08f); }
    maxMs = jmin (6000.0f, jmax (maxMs, 250.0f));
    auto a = r.reduced (16, 12); a.removeFromLeft (14);
    const float mid = a.getCentreY(), h = a.getHeight() * 0.5f - 12;
    auto X = [&] (float ms) { return a.getX() + a.getWidth() * ms / maxMs; };
    g.setFont (theme::font (11.0f));
    const float st = maxMs > 3000 ? 1000.0f : maxMs > 1200 ? 250.0f : maxMs > 500 ? 100.0f : 50.0f;
    for (float m = 0; m < maxMs; m += st)
    {
        g.setColour (theme::lineSoft); g.drawVerticalLine ((int) X (m), a.getY(), a.getBottom());
        g.setColour (theme::mute); g.drawText (String (roundToInt (m)) + " ms", Rectangle<float> (X (m) + 4, a.getBottom() - 12, 60, 14), Justification::left);
    }
    g.setColour (theme::line); g.drawHorizontalLine ((int) mid, a.getX(), a.getRight());
    // primeros ecos de la cola, en tenue
    std::array<std::vector<int>, 2> O; if (! gate && ! simple) O = hole::Hall::firstEchoes (p.algorithm, p.size);
    const float vE = p.volume[0], vT = p.volume[1];
    const float aTail = p.muteTail ? 0.12f : 0.45f, aEarly = p.muteEarly ? 0.2f : 1.0f;      // lo silenciado se ve apagado
    float w[6] {}; if (! gate && ! simple) hole::Hall::tapWeights (p.algorithm, p.time, w);
    for (int s = 0; s < 2; ++s)
    {
        const Colour c = s ? cR : cL; const float dir = s ? 1.0f : -1.0f;
        auto stem = [&] (float ms, float lev, float thick, Colour col) { if (std::abs (lev) < 0.002f || ms > maxMs) return; const float y = mid + dir * h * jlimit (0.04f, 1.0f, std::sqrt (std::abs (lev))); g.setColour (col); g.drawLine (X (ms), mid, X (ms), y, thick); };
        for (auto& e : marks[s]) stem (e.ms, e.level * (e.tail ? vT : vE), e.tail ? 1.5f : 2.0f, (e.second ? c.interpolatedWith (theme::ink, 0.55f) : c).withAlpha (e.tail ? aTail * 1.4f : 0.85f * aEarly));
        if (! simple) for (int t : { (int) hole::pre1, (int) hole::pre2, (int) hole::crossPre, (int) hole::pre2nd, (int) hole::crossPre2 }) if (hole::tapExists (p.algorithm, t))
            for (size_t k = 0; k < O[(size_t) s].size(); ++k) stem (p.tap[t][s].words * p.timeScale * 0.025f + (float) O[(size_t) s][k] * 0.025f, vT * p.tap[t][s].level * w[k % 6], 1.5f, c.withAlpha (aTail));
        if (gate)
        {
            for (int from = 0; from < 2; ++from)          // el centro recibe de los dos lados
                for (auto& q : hole::Hall::gateEchoes (p, 2)) stem (p.tap[hole::crossPre][from].words * p.timeScale * 0.025f + (float) q.words * 0.025f, vT * 0.5f * p.tap[hole::crossPre][from].level * p.gate.center[s] * q.gain, 1.5f, theme::ink.withAlpha (aTail));
            for (int t : { (int) hole::pre1, (int) hole::pre2 })
                for (auto& q : hole::Hall::gateEchoes (p, s)) stem (p.tap[t][s].words * p.timeScale * 0.025f + (float) q.words * 0.025f, vT * 0.5f * p.tap[t][s].level * q.gain, 1.5f, c.withAlpha (aTail * 1.6f));
        }
        for (int t : { (int) hole::er1, (int) hole::er2, (int) hole::er3, (int) hole::er2nd, (int) hole::crossEr }) if (hole::tapExists (p.algorithm, t))
        {
            auto q = p.tap[t][s]; q.level *= vE; const float ms = q.words * p.timeScale * 0.025f;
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

NumberBase::NumberBase (Colour c) : col (c)
{
    setSliderStyle (Slider::LinearBar); setVelocityBasedMode (true);
    setColour (Slider::textBoxTextColourId, theme::ink); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
}
Number::Number (HoleProcessor& p, const String& id, Colour c) : NumberBase (c), att (p.apvts, id, *this)
{
    auto* q = p.apvts.getParameter (id); setName (id); setTitle (q->getName (64)); setDoubleClickReturnValue (false, q->getDefaultValue());
}
void NumberBase::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::panel2); g.fillRoundedRectangle (r, 5);
    const bool bi = getMinimum() < 0; const float f = (float) valueToProportionOfLength (getValue());
    auto b = r.reduced (2); b = b.removeFromBottom (3);
    g.setColour (col.withAlpha (0.9f));
    if (bi) { const float c = b.getX() + b.getWidth() * (float) valueToProportionOfLength (0), x = b.getX() + b.getWidth() * f; g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (c, x), b.getY(), jmax (c, x), b.getBottom())); }
    else g.fillRect (b.withWidth (b.getWidth() * f));
}

// ───────── listas de ecos ─────────
EcoList::EcoList (HoleProcessor& p, int q) : proc (p), set (q)
{
    table.rows = HoleProcessor::ecoCount (set);
    for (int k = 0; k < table.rows; ++k) for (int s = 0; s < 2; ++s) for (int v = 0; v < 2; ++v)
    {
        auto* n = cells.add (new NumberBase (s ? cR : cL)); n->setName ("eco" + String (set) + "_" + String (k) + (s ? "r" : "l") + (v ? "n" : "t"));
        n->setTitle ("Early Ref. " + String (k + 1) + (s ? " R" : " L") + (v ? " Level" : " Time"));
        if (v) { n->setRange (-100, 100, 0.1); n->textFromValueFunction = [] (double x) { return String (x, 1).replaceCharacter ('.', ',') + " %"; }; }
        else { n->setNormalisableRange ({ 0.025, 819.175, 0.025, 0.4 }); n->textFromValueFunction = [] (double x) { return String (x, 2).replaceCharacter ('.', ',') + " ms"; }; }
        n->valueFromTextFunction = [] (const String& t) { return t.replaceCharacter (',', '.').retainCharacters ("-0123456789.").getDoubleValue(); }; n->updateText();
        n->onValueChange = [this, n, k, s, v] { proc.setEco (set, k, s, v == 1, (float) (v ? n->getValue() * 0.01 : n->getValue() * 40)); if (v) cells[cells.indexOf (n) - 1]->setAlpha (n->getValue() != 0 ? 1.0f : 0.45f); };
        table.addAndMakeVisible (n);
    }
    view.setViewedComponent (&table, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (10); addAndMakeVisible (view); refresh();
}
void EcoList::refresh()
{
    const int v = proc.ecoVersion.load(); if (v == seen) return;
    seen = v; int i = 0;
    for (int k = 0; k < table.rows; ++k) for (int s = 0; s < 2; ++s)
    {
        const float l = proc.eco (set, k, s, true);
        if (! cells[i]->isMouseButtonDown()) cells[i]->setValue (proc.eco (set, k, s, false) * 0.025, dontSendNotification);
        cells[i]->setAlpha (l != 0 ? 1.0f : 0.45f);
        if (! cells[i + 1]->isMouseButtonDown()) cells[i + 1]->setValue (l * 100, dontSendNotification);
        i += 2;
    }
}
void EcoList::resized()
{
    view.setBounds (getLocalBounds().withTrimmedTop (18)); const int w = getWidth() - 12; table.setSize (w, table.rows * rowH);
    const float c = (w - 30) / 4.0f; int i = 0;
    for (int k = 0; k < table.rows; ++k) for (int q = 0; q < 4; ++q) cells[i++]->setBounds (30 + roundToInt (q * c), k * rowH, roundToInt (c) - 6, rowH - 3);
}
void EcoList::paint (Graphics& g)
{
    g.setFont (theme::font (12.0f)); const float c = (getWidth() - 42) / 4.0f;
    for (int q = 0; q < 4; ++q) { g.setColour (q < 2 ? cL : cR); g.drawText (String (q < 2 ? "L" : "R") + (q & 1 ? "  nivel" : "  tiempo"), 30 + roundToInt (q * c), 0, roundToInt (c) - 6, 16, Justification::centred); }
}
void EcoList::Table::paint (Graphics& g)
{
    g.setColour (theme::mute); g.setFont (theme::font (11.0f)); for (int k = 0; k < rows; ++k) g.drawText (String (k + 1), 0, k * rowH, 24, rowH - 3, Justification::centredLeft);
}

// ───────── dobles ─────────
SlotPanel::SlotPanel (HoleProcessor& p, int q) : proc (p), slot (q) { refresh(); }
void SlotPanel::refresh()
{
    const int t = roundToInt (proc.apvts.getRawParameterValue ("s" + String (slot + 1) + "type")->load());
    if (t != shown) build (t);
    if (list != nullptr) list->refresh();
    for (auto* c : cells) if (auto* b = dynamic_cast<Pill*> (c)) { const bool on = proc.apvts.getRawParameterValue (b->getName())->load() > 0.5f; b->setOn (on); b->setButtonText (b->getName().endsWith ("cph") ? (on ? "Invertida" : "Normal") : on ? u8 ("Al revés") : String ("Normal")); }
}
void SlotPanel::build (int type)
{
    using namespace hole; shown = type; atts.clear(); cells.clear(); list.reset(); labels.clear(); rowOf.clear(); colOf.clear();
    struct R { const char* name; std::vector<int> f; };
    static const std::vector<R> rows[numMonoTypes] {
        { { u8"Reverb Time · High", { sTime, sHigh } }, { u8"Size · Spread", { sSize, sSpread } }, { "Predelay", { sPre1T, sPre1L } }, { "2nd Predelay", { sPre2T, sPre2L } }, { "Early Ref.", { sErTL, sErLL, sErTR, sErLR } }, { "Center Phase", { sPhase } } },
        { { "Gate Time", { sGateL, sGateR } }, { "Envelope Form", { sFormL, sFormR } }, { u8"Dirección", { sRevL, sRevR } }, { "Envelope Time", { sEnvL, sEnvR } }, { u8"Release · Size · Spr.", { sRelease, sSize, sSpread } }, { "Predelay 1", { sPre1T, sPre1L } }, { "Predelay 2", { sPre2T, sPre2L } }, { "Early Ref.", { sErTL, sErLL, sErTR, sErLR } } },
        { { "Predelay", { sPre1T, sPre1L } } },
        { { "Tap 1", { sT1L, sL1L, sT1R, sL1R } }, { "Tap 2", { sT2L, sL2L, sT2R, sL2R } }, { "Feedback", { sFbT, sFbL } }, { "Rotate PEQ", { sPeqF, sPeqG, sPeqQ } }, { u8"Rot. Bass · Treble", { sRbF, sRbG, sRtF, sRtG } }, { "Bass", { sBfL, sBgL, sBfR, sBgR } }, { "Treble", { sTfL, sTgL, sTfR, sTgR } }, { "Dry Output", { sDryL, sDryR } } },
        { { "Predelay", { sPre1T, sPre1L, sPfb } }, { u8"Pre. Bass · Treble", { sPbF, sPbG, sPtF, sPtG } }, { "Main In Predelay", { sMpL, sMpR } }, { "Main In Dry", { sMdL, sMdR } }, { "Feedback", { sFtL, sFlL, sFtR, sFlR } }, { "Feedback Bass", { sXbFL, sXbGL, sXbFR, sXbGR } }, { "Feedback Treble", { sXtFL, sXtGL, sXtFR, sXtGR } }, { "Dry Output", { sDryL, sDryR } } } };
    auto put = [this] (Component* c, int row, int col) { cells.add (c); rowOf.add (row); colOf.add (col); addAndMakeVisible (c); };
    auto side = [] (const String& n) { return n.endsWith (" L") ? cL : n.endsWith (" R") ? cR : theme::mute; };
    for (auto& r : rows[type])
    {
        const int row = labels.size(); labels.add (u8 (r.name)); int col = 0;
        for (int f : r.f)
        {
            const auto& i = fieldInfo (f); const String id = HoleProcessor::slotId (slot, f); const Colour c = side (i.name);
            if (i.unit == 'f') { auto* b = new ComboBox(); b->addItemList ({ "Linear 1", "Linear 2", "Exp. 1", "Exp. 2" }, 1); b->setName (id); b->setTitle (i.name); put (b, row, col); atts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *b)); }
            else if (i.unit == 'b') { auto* b = new Pill ("Normal"); b->setName (id); b->colour = c; b->onClick = [this, id] { auto* q = proc.apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }; put (b, row, col); }
            else put (new Number (proc, id, c), row, col);
            ++col;
        }
    }
    if (type == monoEarly) { list = std::make_unique<EcoList> (proc, slot + 1); addAndMakeVisible (*list); }
    // conexiones
    auto line = [&] (const char* name, std::initializer_list<const char*> ids) { const int row = 100 + (labels.size()); labels.add (u8 (name)); int col = 0; for (auto* id : ids) { put (new Number (proc, id, side (proc.apvts.getParameter (id)->getName (64))), row, col++); } };
    if (slot == 0) { line (u8"Entrada · Salida L, R", { "revl", "outl", "outr" }); line (u8"Envío a la 2", { "sndl", "sndr" }); }
    else { line ("Entrada", { "revr" }); line ("Directo", { "dirl", "dirr" }); }
    resized(); repaint();
}
void SlotPanel::resized()
{
    if (getWidth() == 0) return;
    const int step = 27, lab = 132, n = labels.size(); const float c = (getWidth() - lab) / 4.0f;
    for (int i = 0; i < cells.size(); ++i)
    {
        const int r = rowOf[i]; const int y = r >= 100 ? getHeight() - (n - (r - 100)) * step : r * step;
        cells[i]->setBounds (lab + roundToInt (colOf[i] * c), y, roundToInt (c) - 6, step - 3);
    }
    if (list != nullptr) list->setBounds (0, step + 4, getWidth(), getHeight() - 3 * step - 14);
}
void SlotPanel::paint (Graphics& g)
{
    const int step = 27, n = labels.size(), conn = getHeight() - 2 * step;
    g.setFont (theme::font (12.5f)); g.setColour (theme::ink);
    for (int i = 0; i < n; ++i) g.drawText (labels[i], 0, i >= n - 2 ? conn + (i - n + 2) * step : i * step, 130, step - 3, Justification::centredLeft);
    g.setColour (theme::line); g.drawHorizontalLine (conn - 3, 0, (float) getWidth());
}

// ───────── efectos ─────────
FxPanel::FxPanel (HoleProcessor& p, int q) : proc (p), slot (q) { refresh(); }
void FxPanel::refresh()
{
    const int t = roundToInt (proc.apvts.getRawParameterValue (slot ? "xbtype" : "xatype")->load()); if (t != shown) build (t);
    if (shown == hole::fxGate) repaint (roundToInt (getWidth() * 0.4f), 58, getWidth(), 60);
    for (auto* c : cells) if (auto* b = dynamic_cast<Pill*> (c)) { const bool on = proc.apvts.getRawParameterValue (b->getName())->load() > 0.5f; b->setOn (on); b->setButtonText (on ? "Invertida" : "Normal"); }
}
void FxPanel::build (int type)
{
    shown = type; atts.clear(); cells.clear(); labels.clear();
    for (int f : hole::fxFields (type))
    {
        const auto& i = hole::fxInfo (f); const String id = HoleProcessor::fxId (slot, f), n = String (i.name).trim(); labels.add (n); Component* c;
        const Colour col = n.endsWith (" L") ? cL : n.endsWith (" R") ? cR : theme::mute;
        if (i.unit == 'g' || i.unit == 'o' || i.unit == 'a') { auto* b = new ComboBox(); b->addItemList (i.unit == 'g' ? HoleProcessor::fxTriggers() : i.unit == 'a' ? HoleProcessor::panTriggers() : HoleProcessor::fxWaves(), 1); b->setName (id); b->setTitle (n); atts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *b)); c = b; }
        else if (i.unit == 'b') { auto* b = new Pill ("Normal"); b->setName (id); b->colour = col; b->onClick = [this, id] { auto* q = proc.apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }; c = b; }
        else c = new Number (proc, id, col);
        addAndMakeVisible (cells.add (c));
    }
    resized(); repaint();
}
void FxPanel::resized() { const float w = getWidth() / 5.0f; for (int i = 0; i < cells.size(); ++i) cells[i]->setBounds (roundToInt ((i % 5) * w), 18 + (i / 5) * 58, roundToInt (w) - 10, 28); }
void FxPanel::paint (Graphics& g)
{
    g.setFont (theme::font (12.5f)); const float w = getWidth() / 5.0f;
    for (int i = 0; i < labels.size(); ++i) { g.setColour (labels[i].endsWith (" L") ? cL : labels[i].endsWith (" R") ? cR : theme::mute); g.drawText (labels[i], roundToInt ((i % 5) * w), (i / 5) * 58, roundToInt (w) - 10, 17, Justification::centred); }
    if (shown == hole::fxGate)
    {   // lo que le llega, con la misma escala que Threshold
        const auto& e = proc.effect (slot); const bool open = e.seenOpen.load(); const float level = e.seenLevel.load() * 100;
        auto r = Rectangle<float> (2 * w + 6, 76, 3 * w - 16, 28); g.setColour (open ? theme::acc : theme::mute.withAlpha (0.35f)); g.fillEllipse (r.getX(), r.getCentreY() - 5, 10, 10);
        g.setColour (open ? theme::ink : theme::mute); g.drawText ((open ? "Abierto" : level > 0.5f ? u8 ("Cerrado: no llega a Threshold") : String ("Cerrado")) + String (u8 (" · le llega ")) + String (roundToInt (level)) + " %", r.withTrimmedLeft (18), Justification::centredLeft);
    }
    if (labels.isEmpty()) { g.setColour (theme::mute); g.drawText (slot ? u8 ("Sin efecto después de la reverb") : String ("Sin efecto antes de la reverb"), getLocalBounds(), Justification::centred); }
}

// ───────── ventana ─────────
HoleEditor::HoleEditor (HoleProcessor& p) : AudioProcessorEditor (p), proc (p), map (p), fxPre (p, 0), fxPost (p, 1), ecoList (p, 0), slot1 (p, 0), slot2 (p, 1)
{
    setLookAndFeel (&look);
    panel.draw = [this] (Graphics& g) { paintPanel (g); };
    panel.setSize (W, H); addAndMakeVisible (panel);
    panel.addAndMakeVisible (map);
    panel.addAndMakeVisible (presets); for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &moreBtn }) panel.addAndMakeVisible (b); panel.addChildComponent (nameBox); panel.addAndMakeVisible (link); panel.addAndMakeVisible (eqBtn); panel.addAndMakeVisible (note);
    presets.setTitle ("Preset"); note.setFont (theme::font (12.5f)); note.setColour (Label::textColourId, theme::mute);

    for (auto& k : { std::pair<const char*, const char*> { "time", "Reverb Time" }, { "size", "Size" }, { "spread", "Spread" }, { "scale", "Time Scale" }, { "high", "Rotate High" }, { "basshz", "Rotate Bass Freq" }, { "bassdb", "Rotate Bass Level" }, { "presence", "Presence" }, { "grel", "Release Form" },
                       { "sdrive", "Empuje" }, { "stime", "Duración" }, { "stone", "Brillo" } })
        panel.addAndMakeVisible (main.add (new Knob (proc, k.first, u8 (k.second))));
    for (auto& k : { std::pair<const char*, const char*> { "eqbh", "Bass Freq" }, { "eqbd", "Bass Level" }, { "eqmh", "PEQ Freq" }, { "eqmd", "PEQ Level" }, { "eqmq", "PEQ Q" }, { "eqth", "Treble Freq" }, { "eqtd", "Treble Level" } })
        for (int q = 0; q < 4; ++q) panel.addChildComponent (eq[q].add (new Knob (proc, (q < 2 ? "eq" : "pre") + String (k.first).substring (2) + (q & 1 ? "r" : ""), k.second)));
    panel.addChildComponent (fxPre); panel.addChildComponent (fxPost);
    for (int q = 0; q < 2; ++q) { auto& c = fxType[q]; c.addItemList (HoleProcessor::fxNames(), 1); c.setName (q ? "xbtype" : "xatype"); c.setTitle (q ? u8 ("Efecto de después") : String ("Efecto de antes")); panel.addChildComponent (c); fxAtt[q] = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, c.getName(), c); }
    for (auto& k : { std::pair<const char*, const char*> { "color", "COLOR" }, { "move", "Movimiento" }, { "fb", "Feedback" }, { "shim", "Shimmer" }, { "shimst", "Tono" }, { "fblow", "Graves" }, { "fbhigh", "Brillo" } }) panel.addChildComponent (extra.add (new Knob (proc, k.first, k.second)));
    for (int i = 0; i < 2; ++i) extra[i]->slider.getProperties().set ("mark", 0.7);      // rayita: el Blackhole del usuario
    for (auto* b : { &infBtn, &frzBtn }) { b->colour = theme::accSoft; panel.addChildComponent (b); }
    infBtn.setName ("infinitebtn"); frzBtn.setName ("freezebtn"); colorTab.setName ("tabcolor");
    infBtn.onClick = [this] { flip ("infinite"); }; frzBtn.onClick = [this] { flip ("freeze"); };
    // Inversa: pestaña propia
    for (auto& k : { std::pair<const char*, const char*> { "invtime", "Subida" }, { "invnorm", "Reverb normal" } }) panel.addChildComponent (invKnobs.add (new Knob (proc, k.first, k.second)));
    invBtn.colour = theme::accSoft; invBtn.setName ("invbtn"); invTab.setName ("tabinv"); panel.addChildComponent (invBtn); panel.addAndMakeVisible (invTab);
    invBtn.onClick = [this] { flip ("inv"); }; invTab.onClick = [this] { showInv = true; showColor = showTurbo = showMs = false; showStrip(); };
    // Turbo: pestaña propia
    for (auto& k : { std::pair<const char*, const char*> { "turbot", "Tiempo" }, { "turbofb", "Feedback" }, { "turboamt", "Cantidad" } }) panel.addChildComponent (turboKnobs.add (new Knob (proc, k.first, k.second)));
    turboBtn.colour = theme::accSoft; turboBtn.setName ("turbobtn"); turboTab.setName ("tabturbo"); panel.addChildComponent (turboBtn); panel.addAndMakeVisible (turboTab);
    turboBtn.onClick = [this] { flip ("turbo"); }; turboTab.onClick = [this] { showTurbo = true; showColor = showInv = showMs = false; showStrip(); };
    // M/S: pestaña propia, con el Ancho; lo ultimo de la reverb antes de Salida y Mezcla
    msTab.setName ("tabms"); panel.addAndMakeVisible (msTab); msTab.onClick = [this] { showMs = true; showColor = showInv = showTurbo = false; showStrip(); };
    widthKnob = std::make_unique<Knob> (proc, "width", "Ancho"); widthKnob->slider.getProperties().set ("zero", 100.0); panel.addChildComponent (*widthKnob);
    blurBtn.colour = theme::accSoft; blurBtn.setName ("blurbtn"); panel.addChildComponent (blurBtn); blurBtn.onClick = [this] { flip ("invblur"); };
    whisBtn.colour = theme::accSoft; whisBtn.setName ("swhisbtn"); panel.addChildComponent (whisBtn); whisBtn.onClick = [this] { flip ("swhis"); };
    panel.addAndMakeVisible (out.add (new Knob (proc, "mix", "Mezcla"))); panel.addAndMakeVisible (out.add (new Knob (proc, "gain", "Salida")));

    // orden: fila, lado, tiempo/nivel
    nums.add (new Number (proc, "revl", cL)); nums.add (new Number (proc, "revr", cR));
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) nums.add (new Number (proc, HoleProcessor::tapId (t, s, k == 1), s ? cR : cL));
    nums.add (new Number (proc, "gol", cL)); nums.add (new Number (proc, "gor", cR));
    nums.add (new Number (proc, "ersend", cL)); nums.add (new Number (proc, "dirl", cL)); nums.add (new Number (proc, "dirr", cR));
    for (auto* n : nums) panel.addAndMakeVisible (n);
    for (auto* c : { (Component*) &ecoList, (Component*) &slot1, (Component*) &slot2, (Component*) &type1, (Component*) &type2 }) panel.addChildComponent (c);
    for (auto* t : { &type1, &type2 }) t->addItemList ({ "Plate", "Gate", "Early Reflection", "Delay 1", "Delay 2" }, 1);
    type1.setName ("s1type"); type2.setName ("s2type"); type1.setTitle ("Reverb 1"); type2.setTitle ("Reverb 2");
    typeAtt1 = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "s1type", type1); typeAtt2 = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "s2type", type2);
    pans.add (new Number (proc, "panl", cL)); pans.add (new Number (proc, "panr", cR)); pans.add (new Number (proc, "lvl", cL)); pans.add (new Number (proc, "lvr", cR)); pans.add (new Number (proc, "ingain", theme::mute)); pans.add (new Number (proc, "vole", theme::mute)); pans.add (new Number (proc, "volt", theme::mute)); pans.add (new Number (proc, "delay", theme::mute)); for (int i : { 5, 6 }) pans[i]->setVelocityModeParameters (4.0, 1, 0.05);      // mas agiles que los demas
    for (auto* n : pans) panel.addAndMakeVisible (n);
    for (int k = 0; k < 3; ++k)
    {
        auto& b = locks[k]; b.setName (String ("lock") + HoleProcessor::lockId (k)); b.setTitle (String ("Fijar ") + (k == 0 ? "Mezcla" : k == 1 ? "Entrada" : "Salida"));
        b.setTooltip (u8 ("Cerrado: no cambia al elegir otro preset")); b.on = proc.locked (k); panel.addAndMakeVisible (b);
        b.onClick = [this, k] { proc.setLocked (k, ! proc.locked (k)); locks[k].on = proc.locked (k); locks[k].repaint(); };
    }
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
    pair (0, 1); pair (2 + hole::numTaps * 4, 3 + hole::numTaps * 4); pair (5 + hole::numTaps * 4, 6 + hole::numTaps * 4); for (int t = 0; t < hole::numTaps; ++t) for (int k = 0; k < 2; ++k) pair (2 + t * 4 + k, 2 + t * 4 + 2 + k);
    link.setOn ((bool) proc.apvts.state.getProperty ("link", true));
    link.onClick = [this] { link.setOn (! link.isOn()); proc.apvts.state.setProperty ("link", link.isOn(), nullptr); };
    eqBtn.onClick = [this] { flip (showPre ? "pre" : "eq"); };
    for (auto* b : { &hallBtn, &roomBtn, &plateBtn, &gateBtn, &earlyBtn, &dualBtn, &springBtn, &preTab, &postTab, &colorTab, &eqPage, &fxPage, &eqLink, &eqSide }) panel.addAndMakeVisible (b);
    auto alg = [this] (int n) { auto* q = proc.apvts.getParameter ("algo"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) n)); q->endChangeGesture(); };
    hallBtn.onClick = [alg] { alg (0); }; roomBtn.onClick = [alg] { alg (1); }; plateBtn.onClick = [alg] { alg (2); }; gateBtn.onClick = [alg] { alg (3); }; earlyBtn.onClick = [alg] { alg (4); }; dualBtn.onClick = [alg] { alg (5); }; springBtn.onClick = [alg] { alg (6); };
    preTab.setName ("tabpre"); postTab.setName ("tabpost"); eqPage.setName ("pageeq"); fxPage.setName ("pagefx"); eqLink.setName ("eqlinkbtn"); eqSide.setName ("eqsidebtn");
    preTab.onClick = [this] { showPre = true; showColor = showInv = showTurbo = showMs = false; showStrip(); }; postTab.onClick = [this] { showPre = false; showColor = showInv = showTurbo = showMs = false; showStrip(); }; colorTab.onClick = [this] { showColor = true; showInv = showTurbo = showMs = false; showStrip(); };
    eqPage.onClick = [this] { showFx = false; showStrip(); }; fxPage.onClick = [this] { showFx = true; showStrip(); };
    // Al separar los lados, el derecho empieza donde estaba el izquierdo
    eqLink.onClick = [this]
    {
        const String i = showPre ? "pre" : "eq"; auto& a = proc.apvts; const bool was = a.getRawParameterValue (i + "link")->load() > 0.5f;
        if (was) for (auto* f : { "bh", "bd", "mh", "md", "mq", "th", "td" }) { auto* q = a.getParameter (i + f + "r"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (a.getRawParameterValue (i + f)->load())); q->endChangeGesture(); }
        flip (i + "link"); showStrip();
    };
    eqSide.onClick = [this] { eqRight = ! eqRight; showStrip(); };
    presets.setName ("presets"); saveBtn.setName ("guardar"); moreBtn.setName ("mas"); prevBtn.setName ("anterior"); nextBtn.setName ("siguiente"); nameBox.setName ("nombre");
    prevBtn.setTitle ("Preset anterior"); nextBtn.setTitle ("Preset siguiente"); nameBox.setTitle ("Nombre del preset");
    nameBox.setFont (theme::font (14.0f)); nameBox.setJustification (Justification::centredLeft); nameBox.setIndents (10, 0); nameBox.setInputRestrictions (60);
    nameBox.onReturnKey = [this] { answer (true); }; nameBox.onEscapeKey = [this] { answer (false); }; nameBox.onTextChange = [this] { replaceOk = false; };
    prevBtn.onClick = [this] { step (-1); }; nextBtn.onClick = [this] { step (1); };
    saveBtn.onClick = [this]
    {
        if (asking != Ask::none) answer (true);
        else if (proc.presetIsUser && HoleProcessor::userFile (proc.presetName).existsAsFile()) { say (proc.saveUser (proc.presetName) ? "Guardado." : "No se ha podido guardar."); }
        else ask (Ask::saveAs);
    };
    moreBtn.onClick = [this]
    {
        if (asking != Ask::none) { answer (false); return; }
        PopupMenu m; m.setLookAndFeel (&look); const bool user = proc.presetIsUser;
        m.addItem (doSaveAs, u8 ("Guardar como…")); m.addItem (doRename, u8 ("Cambiar el nombre…"), user); m.addItem (doRemove, u8 ("Borrar…"), user); m.addSeparator();
        m.addItem (doFolder, "Abrir la carpeta de mis presets"); m.addItem (doSysex, u8 ("Abrir SysEx…"));
        const Component::SafePointer<HoleEditor> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (moreBtn), [safe] (int r) { if (safe != nullptr && r > 0) safe->action (r); });
    };
    presets.onChange = [this] { if (const int i = presets.getSelectedId(); i > 0) choose (i); };
    proc.restoreSysex(); fillPresets();

    const int b = 12; int y = 64;
    map.setBounds (b, y, W - 2 * b, 178);
    presets.setBounds (508, 18, 188, 30); nameBox.setBounds (508, 18, 244, 30); prevBtn.setBounds (700, 18, 24, 30); nextBtn.setBounds (728, 18, 24, 30); saveBtn.setBounds (758, 18, 78, 30); moreBtn.setBounds (842, 18, 76, 30); note.setBounds (922, 18, W - 930, 30); note.setMinimumHorizontalScale (0.8f);
    link.setBounds (484, 254, 116, 26); muteE.setBounds (268, 254, 132, 26); pans[5]->setBounds (404, 254, 70, 26); muteT.setBounds (944, 254, 112, 26); pans[6]->setBounds (1060, 254, 76, 26);
    arrange();
    { int x = 158; for (auto* b : { &hallBtn, &roomBtn, &plateBtn, &gateBtn, &earlyBtn, &dualBtn, &springBtn }) { const int w = b == &springBtn ? 56 : 44; b->setBounds (x, 18, w, 30); x += w + 4; } }
    ecoList.setBounds (640, 284, 496, 282); slot1.setBounds (24, 290, 582, 276); slot2.setBounds (640, 290, 496, 276);
    type1.setBounds (112, 254, 150, 26); type2.setBounds (728, 254, 150, 26);
    for (int s = 0; s < 6; ++s) pans[s < 4 ? s : s == 4 ? 4 : 7]->setBounds (1080, 586 + (s < 4 ? s + 1 : s == 4 ? 0 : 5) * 21, 50, 19);      // Entrada, la primera; Retraso, la ultima
    locks[0].setBounds (898, 590, 14, 14); locks[2].setBounds (969, 590, 14, 14); locks[1].setBounds (1133, 588, 14, 14);
    // Franja de abajo: a la izquierda, dos columnas de botones iguales; a la derecha, Color, Inversa, Turbo y M/S; en medio, lo de cada pestaña (de 190 a 790)
    { const int a = 16, b = 100, w = 80, h = 26;
      preTab.setBounds (a, 588, w, h); postTab.setBounds (b, 588, w, h); eqPage.setBounds (a, 618, w, h); fxPage.setBounds (b, 618, w, h);
      eqBtn.setBounds (a, 648, w, h); for (auto& c : fxType) c.setBounds (a, 648, b + w - a, h);
      eqLink.setBounds (a, 678, w, h); eqSide.setBounds (b, 678, w, h);
      colorTab.setBounds (798, 588, 86, h); invTab.setBounds (798, 618, 86, h); turboTab.setBounds (798, 648, 86, h); msTab.setBounds (798, 678, 86, h); }
    for (auto& e : eq) for (int i = 0; i < e.size(); ++i) e[i]->setBounds (192 + i * 74, 590, 74, 116);
    widthKnob->setBounds (194, 590, 84, 116);
    fxPre.setBounds (190, 592, 600, 110); fxPost.setBounds (190, 592, 600, 110);
    for (int i = 0; i < extra.size(); ++i) extra[i]->setBounds (190 + i * 68 + (i > 1 ? 10 : 0) + (i > 4 ? 10 : 0), 590, 68, 116);
    infBtn.setBounds (698, 598, 90, 26); frzBtn.setBounds (698, 630, 90, 26);
    invBtn.setBounds (194, 600, 150, 28); blurBtn.setBounds (194, 634, 150, 26); for (int i = 0; i < invKnobs.size(); ++i) invKnobs[i]->setBounds (356 + i * 88, 590, 84, 116);
    turboBtn.setBounds (194, 600, 150, 28); for (int i = 0; i < turboKnobs.size(); ++i) turboKnobs[i]->setBounds (352 + i * 84, 590, 82, 116);
    whisBtn.setBounds (640, 436, 122, 26);
    for (int i = 0; i < 2; ++i) out[i]->setBounds (900 + i * 68, 590, 68, 116);
    showStrip();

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
    const bool early = a == hole::algEarly, dual = a == hole::algDual, spring = a == hole::algSpring;
    for (int i = co + 2; i < co + 5; ++i) nums[i]->setVisible (early);
    for (int s = 0; s < 2; ++s) nums[s]->setVisible (! dual && ! spring);
    ecoList.setVisible (early); link.setVisible (! dual && ! spring); whisBtn.setVisible (spring);
    for (auto* c : { (Component*) &slot1, (Component*) &slot2, (Component*) &type1, (Component*) &type2 }) c->setVisible (dual);
    int y = 306;
    for (auto& r : rows (a))
    {
        for (int s = 0; s < 2; ++s)
        {
            const int x = 250 + s * 178;
            if (r.tap == -3) { if (s == 0) nums[co + 2]->setBounds (x + 88, y, 80, h); }
            else if (r.tap < 0) nums[r.tap == -1 ? s : r.tap == -4 ? co + 3 + s : co + s]->setBounds (x + 88, y, 80, h);
            else for (int k = 0; k < 2; ++k) nums[2 + r.tap * 4 + s * 2 + k]->setBounds (x + k * 88, y, k ? 80 : 84, h);
        }
        y += step;
    }
    // mandos de la cola: cada tipo, los que tiene en el hardware
    static const StringArray inGate { "size", "spread", "grel", "presence", "scale" }, inSpring { "sdrive", "stime", "stone" };
    for (int i = 0; i < main.size(); ++i)
    {
        const String id = main[i]->slider.getName(); const int g = inGate.indexOf (id), sp = inSpring.indexOf (id);
        main[i]->setVisible (spring ? sp >= 0 : sp >= 0 ? false : early ? id == "scale" : dual ? false : gate ? g >= 0 : id != "grel" && ! (a == hole::algPlate && id.startsWith ("bass")));
        if (sp >= 0) main[i]->setBounds (640 + sp * 126, 290, 122, 126);
        else if (early) main[i]->setBounds (24, 440, 122, 126);
        else if (gate && g >= 0) main[i]->setBounds (638 + g * 101, 432, 98, 126);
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

void HoleEditor::showStrip()
{
    const bool col = showColor && ! showInv && ! showTurbo, inv = showInv && ! showTurbo;
    for (auto* k : extra) k->setVisible (col); infBtn.setVisible (col); frzBtn.setVisible (col);
    for (auto* k : invKnobs) k->setVisible (inv); invBtn.setVisible (inv);
    for (auto* k : turboKnobs) k->setVisible (showTurbo); turboBtn.setVisible (showTurbo);
    for (auto* b : { (Component*) &eqPage, (Component*) &fxPage }) b->setVisible (! showColor && ! showInv && ! showTurbo && ! showMs);
    widthKnob->setVisible (showMs);
    if (showColor || showInv || showTurbo || showMs)
    {
        for (int q = 0; q < 4; ++q) for (auto* k : eq[q]) k->setVisible (false);
        for (auto* c : { (Component*) &fxPre, (Component*) &fxPost, (Component*) &fxType[0], (Component*) &fxType[1], (Component*) &eqBtn, (Component*) &eqLink, (Component*) &eqSide }) c->setVisible (false);
        blurBtn.setVisible (inv);
        panel.repaint(); return;
    }
    const bool tied = proc.apvts.getRawParameterValue (showPre ? "prelink" : "eqlink")->load() > 0.5f; if (tied) eqRight = false;
    for (int q = 0; q < 4; ++q) for (auto* k : eq[q]) k->setVisible (! showFx && q == (showPre ? 2 : 0) + (eqRight ? 1 : 0));
    fxPre.setVisible (showFx && showPre); fxPost.setVisible (showFx && ! showPre); fxType[0].setVisible (showFx && showPre); fxType[1].setVisible (showFx && ! showPre);
    blurBtn.setVisible (false);
    eqBtn.setVisible (! showFx); eqLink.setVisible (! showFx); eqSide.setVisible (! showFx && ! tied);
    eqLink.setOn (tied); eqSide.setButtonText (eqRight ? "Lado R" : "Lado L"); eqSide.colour = eqRight ? cR : cL; eqSide.setOn (true);
}

juce::String HoleEditor::turboText() const
{
    const double sec = hole::Turbo::seconds (proc.apvts.getRawParameterValue ("turbot")->load(), proc.apvts.getRawParameterValue ("turbofb")->load() * 0.01f);
    return u8 ("Repeticiones: ") + (sec > 600 ? u8 ("sin fin") : sec < 10 ? String (sec, 1).replaceCharacter ('.', ',') + " s" : String (roundToInt (sec)) + " s");
}

void HoleEditor::flip (const String& id) { auto* q = proc.apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); }

void HoleEditor::fillPresets()
{
    presets.clear (dontSendNotification); order.clear(); auto& root = *presets.getRootMenu();
    PopupMenu sub; String family; auto close = [&] { if (family.isNotEmpty()) root.addSubMenu (family, sub); sub.clear(); };
    root.addSectionHeader ("The Hole");
    for (size_t i = 0; i < proc.own.size(); ++i) { if (proc.own[i].family != family) { close(); family = proc.own[i].family; } sub.addItem (100 + (int) i, proc.own[i].name); order.push_back (100 + (int) i); }
    close();
    for (size_t i = 0; i < proc.factory.size(); ++i) { sub.addItem ((int) i + 1, proc.factory[i].name); order.push_back ((int) i + 1); }
    root.addSubMenu ("Halls medidos", sub); sub.clear();
    mine = HoleProcessor::userPresets();
    if (! mine.isEmpty())
    {
        root.addSectionHeader (u8 ("Míos"));
        for (int i = 0; i < mine.size(); ++i) { root.addItem (5000 + i, mine[i]); order.push_back (5000 + i); }
    }
    if (! proc.imported.empty())
    {
        for (size_t i = 0; i < proc.imported.size(); ++i) { const auto& q = proc.imported[i]; sub.addItem (1000 + (int) i, String ((int) i + 1).paddedLeft ('0', proc.imported.size() > 99 ? 3 : 2) + "  " + q.name, q.usable); if (q.usable) order.push_back (1000 + (int) i); }
        root.addSectionHeader ("SysEx"); root.addSubMenu (proc.importedFrom, sub);
    }
    // donde estamos, para las flechas
    if (proc.presetIsUser) currentId = 5000 + jmax (0, mine.indexOf (proc.presetName));
    else if (! proc.edited() || currentId >= 5000) { for (auto* list : { &proc.own, &proc.factory }) for (size_t i = 0; i < list->size(); ++i) if ((*list)[i].name == proc.presetName) currentId = (list == &proc.own ? 100 : 1) + (int) i; }
    shown = {};
}

void HoleEditor::choose (int id)
{
    ask (Ask::none); currentId = id;
    if (id >= 5000) { const auto n = mine[id - 5000]; if (! proc.loadUser (n)) { say (u8 ("No se puede leer «") + n + u8 ("».")); fillPresets(); } }
    else
    {
        auto& list = id >= 1000 ? proc.imported : id >= 100 ? proc.own : proc.factory; const auto i = (size_t) (id - (id >= 1000 ? 1000 : id >= 100 ? 100 : 1)); if (i >= list.size()) return;
        proc.applyPreset (list[i]); say (list[i].otherEffects ? u8 ("Su Autopan lleva algo que The Hole no tiene.") : String());
    }
    shown = {};
}

void HoleEditor::step (int by)
{
    if (order.empty()) return;
    const auto it = std::find (order.begin(), order.end(), currentId); const int n = (int) order.size(), at = it == order.end() ? (by > 0 ? -1 : 0) : (int) (it - order.begin());
    choose (order[(size_t) ((at + by + n) % n)]);
}

void HoleEditor::say (const String& t) { note.setText (t, dontSendNotification); noteTicks = 300; }

void HoleEditor::ask (Ask a)
{
    asking = a; replaceOk = false; const bool typing = a == Ask::saveAs || a == Ask::rename;
    nameBox.setVisible (typing); for (Component* c : { (Component*) &presets, (Component*) &prevBtn, (Component*) &nextBtn }) c->setVisible (! typing);
    saveBtn.setButtonText (a == Ask::none ? "Guardar" : a == Ask::remove ? u8 ("Sí, borrar") : String ("Aceptar")); moreBtn.setButtonText (a == Ask::none ? u8 ("Más…") : String ("Cancelar")); saveBtn.setOn (a != Ask::none); saveBtn.colour = a == Ask::remove ? theme::accSoft : theme::acc;
    if (typing) { nameBox.setText (proc.presetName, false); nameBox.grabKeyboardFocus(); nameBox.selectAll(); say (a == Ask::rename ? "Escribe el nombre nuevo." : "Ponle nombre."); }
    if (a == Ask::remove) say (u8 ("¿Borrar «") + proc.presetName + u8 ("»?"));
}

void HoleEditor::answer (bool yes)
{
    const auto a = asking; if (! yes || a == Ask::none) { ask (Ask::none); say ({}); return; }
    const auto name = HoleProcessor::cleanPresetName (nameBox.getText());
    if (a == Ask::remove) { const auto n = proc.presetName; const bool ok = proc.deleteUser (n); ask (Ask::none); say (ok ? u8 ("Borrado. Está en la papelera.") : String ("No se ha podido borrar.")); fillPresets(); return; }
    if (name.isEmpty()) { say ("Le falta un nombre."); return; }
    const bool same = proc.presetIsUser && name.equalsIgnoreCase (proc.presetName);
    if (! same && ! replaceOk && HoleProcessor::userPresets().contains (name, true))
    {
        if (a == Ask::rename) { say ("Ya hay uno con ese nombre."); return; }
        replaceOk = true; say ("Ya existe. Aceptar: sustituirlo."); return;
    }
    const bool ok = a == Ask::rename ? proc.renameUser (proc.presetName, name) : proc.saveUser (name);
    if (! ok) { say ("No se ha podido guardar."); return; }
    ask (Ask::none); say (a == Ask::rename ? "Nombre cambiado." : "Guardado."); fillPresets();
}

void HoleEditor::action (int r)
{
    if (r == doSaveAs) ask (Ask::saveAs); else if (r == doSysex) openSysex();
    else if (r == doFolder) { HoleProcessor::userFolder().createDirectory(); HoleProcessor::userFolder().revealToUser(); }
    else if (proc.presetIsUser) ask (r == doRename ? Ask::rename : Ask::remove);
}

void HoleEditor::openSysex()
{
    chooser = std::make_unique<FileChooser> (u8 ("Elige un volcado del hardware"), File::getSpecialLocation (File::userDocumentsDirectory), "*.syx;*.SYX");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c)
    {
        const auto f = c.getResult(); if (f == File()) return;
        String m;
        if (proc.loadSysex (f, m) && f.getParentDirectory() != HoleProcessor::sysexFolder())
        {
            const auto d = HoleProcessor::sysexFolder(); d.createDirectory(); const auto t = d.getChildFile (f.getFileName());
            if (f.copyFileTo (t)) t.setLastModificationTime (Time::getCurrentTime());
        }
        fillPresets(); say (m);
    });
}

void HoleEditor::timerCallback()
{
    map.repaint();
    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    const bool eOn = raw ("eq"), pOn = raw ("pre"); arrange();
    eqBtn.setOn (showPre ? pOn : eOn); hallBtn.setOn (shownAlgo == hole::algHall); roomBtn.setOn (shownAlgo == hole::algRoom); plateBtn.setOn (shownAlgo == hole::algPlate); gateBtn.setOn (shownAlgo == hole::algGate); earlyBtn.setOn (shownAlgo == hole::algEarly); dualBtn.setOn (shownAlgo == hole::algDual); springBtn.setOn (shownAlgo == hole::algSpring);
    if (shownAlgo == hole::algEarly) ecoList.refresh(); if (shownAlgo == hole::algDual) { slot1.refresh(); slot2.refresh(); }
    muteE.setOn (raw ("mutee")); muteT.setOn (raw ("mutet"));
    for (int k = 0; k < 3; ++k) if (locks[k].on != proc.locked (k)) { locks[k].on = proc.locked (k); locks[k].repaint(); }
    for (int v = 0; v < 3; ++v) { const bool r = proc.apvts.getRawParameterValue (HoleProcessor::gateId (v, 'd'))->load() > 0.5f; gateDir[v]->setOn (r); gateDir[v]->setButtonText (r ? u8 ("Al revés") : String ("Normal")); }
    { const bool other = showColor || showInv || showTurbo || showMs; msTab.setOn (showMs); msTab.dot = true; msTab.dotOn = std::abs (proc.apvts.getRawParameterValue ("width")->load() - 100) > 0.04f; preTab.setOn (showPre && ! other); postTab.setOn (! showPre && ! other); colorTab.setOn (showColor && ! showInv && ! showTurbo); invTab.setOn (showInv && ! showTurbo); turboTab.setOn (showTurbo); }
    { const bool on = raw ("turbo"); turboBtn.setOn (on); turboBtn.setButtonText (on ? "Turbo encendido" : "Turbo apagado"); turboTab.dot = true; turboTab.dotOn = on; for (auto* k : turboKnobs) k->setAlpha (on ? 1.0f : 0.4f);
      const String d = turboText(); if (d != shownTurbo) { shownTurbo = d; panel.repaint(); } }
    { const bool on = raw ("inv"); invBtn.setOn (on); invBtn.setButtonText (on ? "Inversa encendida" : "Inversa apagada"); invTab.dot = true; invTab.dotOn = on; for (auto* k : invKnobs) k->setAlpha (on ? 1.0f : 0.4f);
      const int lat = proc.getLatencySamples(); if (lat != shownLatency) { shownLatency = lat; panel.repaint(); } }
    whisBtn.setOn (raw ("swhis"));
    infBtn.setOn (raw ("infinite")); frzBtn.setOn (raw ("freeze"));
    colorTab.dot = true; colorTab.dotOn = proc.apvts.getRawParameterValue ("color")->load() > 0 || proc.apvts.getRawParameterValue ("move")->load() > 0 || proc.apvts.getRawParameterValue ("fb")->load() > 0 || raw ("infinite") || raw ("freeze");
    { const bool tail = shownAlgo <= hole::algPlate || shownAlgo == hole::algSpring; infBtn.setAlpha (tail ? 1.0f : 0.4f); frzBtn.setAlpha (tail ? 1.0f : 0.4f); }
    const bool fx0 = proc.apvts.getRawParameterValue ("xatype")->load() > 0.5f, fx1 = proc.apvts.getRawParameterValue ("xbtype")->load() > 0.5f;
    for (auto* b : { &preTab, &postTab, &eqPage, &fxPage }) b->dot = true;       // el punto avisa de lo que esta encendido
    preTab.dotOn = pOn || fx0; postTab.dotOn = eOn || fx1; eqPage.dotOn = showPre ? pOn : eOn; fxPage.dotOn = showPre ? fx0 : fx1;
    eqPage.setOn (! showFx); fxPage.setOn (showFx); eqBtn.setButtonText ((showPre ? pOn : eOn) ? "EQ on" : "EQ off");
    blurBtn.setOn (raw ("invblur"));
    const bool tied = raw (showPre ? "prelink" : "eqlink"); if (! showColor && ! showInv && ! showTurbo && ! showMs && tied != eqLink.isOn()) showStrip();
    for (int q = 0; q < 4; ++q) for (auto* k : eq[q]) k->setAlpha ((q < 2 ? eOn : pOn) ? 1.0f : 0.4f);
    fxPre.refresh(); fxPost.refresh();
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) nums[2 + t * 4 + s * 2]->setAlpha (nums[3 + t * 4 + s * 2]->getValue() != 0 ? 1.0f : 0.45f);   // sin nivel, el tiempo no cuenta
    if (--editedTicks <= 0 || shown.isEmpty()) { editedTicks = 6; const String t = proc.presetName + (proc.edited() ? " *" : ""); if (t != shown) { shown = t; presets.setText (shown, dontSendNotification); } }      // * si se ha movido algo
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
    const bool dual = shownAlgo == hole::algDual, spring = shownAlgo == hole::algSpring;
    g.drawText (dual ? "Reverb 1" : spring ? "Muelle" : shownAlgo == hole::algEarly ? "Entrada" : "Ecos", 24, 254, 200, 26, Justification::centredLeft); g.drawText (dual ? "Reverb 2" : shownAlgo == hole::algEarly ? "Early Reflections" : shownAlgo == hole::algGate ? "Gate" : "Cola", 640, 254, 200, 26, Justification::centredLeft);
    g.setFont (theme::font (12.0f));
    static const char* const ends[6] { "Entrada", "L a R", "R a L", "Nivel L", "Nivel R", "Retraso" };
    for (int s = 0; s < 6; ++s) { g.setColour (s == 0 || s == 5 ? theme::ink : s & 1 ? cL : cR); g.drawText (ends[s], 1028, 586 + s * 21, 48, 19, Justification::centredRight); }
    if (spring)
    {
        g.setColour (theme::ink); g.setFont (theme::font (13.5f));
        g.drawFittedText (u8 ("Tres muelles por lado, medidos con una unidad de muelles. El sonido llega a los 23,7 ms en un golpe limpio y "
                              "luego rebota: cada vuelta, los agudos llegan algo más tarde que los graves.\n\n"
                              "Empuje: como el Input de la unidad. Cada número sube unos 4 dB y, al apretar, satura y se sujeta.\n\n"
                              "Mute Reflexiones quita el primer golpe; Mute Cola, los rebotes. Duración y Brillo, de salida, los de la unidad.\n\n"
                              "Silbidos: los agudos que la unidad suelta tarde, de 4 a 7 kHz y hacia 1,5 s. Apagados de salida."),
                          28, 292, 570, 260, Justification::topLeft, 14);
    }
    if (! dual && ! spring) for (int s = 0; s < 2; ++s)
    {
        g.setColour (s ? cR : cL); g.drawText (String (s ? "R" : "L") + "  tiempo", 250 + s * 178, 284, 84, 18, Justification::centred); g.drawText ("nivel", 338 + s * 178, 284, 80, 18, Justification::centred);
    }
    if (spring) { g.setColour (theme::mute); g.setFont (theme::font (12.0f)); g.drawText (u8 ("Agudos tardíos, 4 a 7 kHz"), 770, 436, 240, 26, Justification::centredLeft); }
    if (showTurbo)
    {
        g.setColour (theme::ink); g.setFont (theme::font (12.5f));
        g.drawFittedText (u8 ("Un delay limpio con mucho feedback delante de la reverb: cada repetición pasa una vez por ella, así que la cola dura lo que duren las repeticiones y no cambia de color.\n"
                              "Cantidad: el volumen de las repeticiones que entran en la reverb."),
                          612, 594, 176, 112, Justification::topLeft, 10);
        g.setColour (theme::mute); g.setFont (theme::font (11.5f)); g.drawText (shownTurbo, 194, 636, 160, 20, Justification::centredLeft);
    }
    if (showInv && ! showTurbo)
    {
        const int lat = proc.getLatencySamples(); const double ms = lat / std::max (1.0, proc.getSampleRate()) * 1000;
        g.setColour (theme::ink); g.setFont (theme::font (12.5f));
        g.drawFittedText (u8 ("La reverb que haya puesta, dada la vuelta: crece antes del sonido y acaba justo en él. Vale con cualquier preset.\n"
                              "Para que pueda sonar antes, todo sale retrasado lo que dure la subida (y un poco más). El DAW lo compensa al mezclar; para tocar en directo no sirve.\n"
                              "Reverb normal: la de siempre, después del sonido. Difuminar: la subida, una nube sin ecos sueltos."),
                          540, 594, 248, 112, Justification::topLeft, 9);
        g.setColour (theme::mute); g.setFont (theme::font (11.5f));
        g.drawText (lat > 0 ? u8 ("Retraso: ") + String (roundToInt (ms)) + " ms" : String (u8 ("Sin retraso")), 194, 666, 150, 20, Justification::centredLeft);
    }
    if (showMs)
    {
        g.setColour (theme::ink); g.setFont (theme::font (12.5f));
        g.drawFittedText (u8 ("Abre o centra toda la reverb. Es su último ajuste, antes de Salida y Mezcla.\nEl sonido original no se toca.\n"
                              "0 %: al centro, en mono. 100 %: tal cual. 200 %: los lados, el doble."),
                          300, 594, 480, 112, Justification::topLeft, 6);
    }
    if (showColor && ! showInv && ! showTurbo)
    {
        g.setColour (theme::mute); g.setFont (theme::font (12.0f));
        g.setFont (theme::font (11.0f));
        g.drawFittedText (shownAlgo <= hole::algPlate || shownAlgo == hole::algSpring ? u8 ("Freeze: además, no entra nada nuevo") : u8 ("Solo en Hall, Room, Plate y Muelle"), 698, 664, 90, 40, Justification::topLeft, 3);
        g.setColour (theme::line); g.fillRect (331, 598, 1, 100); g.fillRect (545, 598, 1, 100);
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
