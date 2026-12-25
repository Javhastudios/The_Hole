// Prueba del plugin completo: sonido, ajustes, estado, SysEx, raton y capturas
#include "PluginEditor.h"
#include <iostream>
using namespace juce;
static int bad = 0;
static void check (bool ok, const String& t) { std::cout << (ok ? "bien  " : "MAL   ") << t << std::endl; if (! ok) ++bad; }
static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static float render (HoleProcessor& p, double sec, double* lateRatio = nullptr)
{
    AudioBuffer<float> b (2, 512); MidiBuffer m; float peak = 0; double e0 = 0, e1 = 0; Random r (3);
    const int n = (int) (sec * 48000 / 512);
    for (int k = 0; k < n; ++k)
    {
        b.clear(); if (k < 20) for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, r.nextFloat() * 1.6f - 0.8f);
        p.processBlock (b, m); const float g = b.getMagnitude (0, 512); if (! std::isfinite (g)) return -1; peak = jmax (peak, g);
        (k < n / 2 ? e0 : e1) += b.getRMSLevel (0, 0, 512);
    }
    if (lateRatio) *lateRatio = e1 / (e0 + 1e-12); return peak;
}
static Component* find (Component& c, const String& name) { for (auto* k : c.getChildren()) { if (k->getName() == name) return k; if (auto* f = find (*k, name)) return f; } return nullptr; }
static void shot (Component& c, const File& f) { f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), o); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const File out = File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "smoke-out"); out.createDirectory();
    {   // Fuente de las cifras del aspecto definitivo: carga, tiene los caracteres y todos miden lo mismo
        const auto f = theme::lcd (20.0f); auto w = [&f] (const String& t) { return GlyphArrangement::getStringWidth (f, t); };
        const float one = w ("0"); bool same = one > 1; for (auto t : { "1", ",", "+", "-", "%", "H", "i", u8"\u00f3", u8"\u00f1" }) same = same && std::abs (w (String::fromUTF8 (t)) - one) < 0.05f;
        check (f.getTypefacePtr() != nullptr && f.getTypefacePtr()->getName().containsIgnoreCase ("Matriz") && same, "Javha Matriz: carga (" + f.getTypefacePtr()->getName() + ") y mide igual en todo");
        Image im (Image::ARGB, 520, 60, true); { Graphics g (im); g.fillAll (Colours::black); g.setColour (Colours::lightgreen); g.setFont (f); g.drawText (String::fromUTF8 (u8"2,00 s  +0,6 dB  Tensi\u00f3n"), 10, 10, 500, 40, Justification::centredLeft); }
        const File o = out.getChildFile ("26-javha-matriz.png"); o.deleteFile(); FileOutputStream os (o); PNGImageFormat().writeImageToStream (im, os);
    }
    HoleProcessor p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    const File sandbox = out.getChildFile ("mis-presets"); sandbox.deleteRecursively(); HoleProcessor::userFolder() = sandbox;       // sin tocar los del usuario
    check (p.own.size() == 68, "68 presets propios"); for (auto& f : p.own) { p.applyPreset (f); p.prepareToPlay (48000, 512); const float g = render (p, 2); if (! (g > 0.02f && g < 4)) check (false, f.name + ": " + String (g, 3)); }
    for (auto& f : p.factory) { p.applyPreset (f); p.prepareToPlay (48000, 512); double l; const float g = render (p, 3, &l); check (g > 0.01f && g < 16, f.name + ": suena, pico " + String (g, 3)); check (l < 0.9, f.name + ": se apaga"); }
    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mix", 0); p.prepareToPlay (48000, 512);
    { AudioBuffer<float> b (2, 512); MidiBuffer m; b.clear(); b.setSample (0, 100, 1); p.processBlock (b, m); check (b.getSample (0, 100) == 1.0f, "mezcla 0: el original pasa intacto y sin retraso"); }
    set ("mix", 100);
    for (double fs : { 44100.0, 96000.0 }) { p.prepareToPlay (fs, 512); check (render (p, 1) > 0.01f, "suena a " + String (fs)); }
    p.prepareToPlay (48000, 512);

    MemoryBlock st; set ("time", 4.2f); p.getStateInformation (st); { HoleProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); check (std::abs (q.current().time - 4.2f) < 0.02f && q.presetName == p.presetName, "el proyecto guarda y recupera los ajustes"); }
    String msg; { const File f = out.getChildFile ("malo.syx"); f.replaceWithText ("hola"); const bool r = p.loadSysex (f, msg); check (! r, "SysEx equivocado: " + msg); f.deleteFile(); }
    if (argc > 2) { const bool r = p.loadSysex (File (String (argv[2])), msg); check (r, "SysEx real: " + msg); int n = 0; for (auto& q : p.imported) if (q.usable) { p.applyPreset (q); p.prepareToPlay (48000, 512); const float g = render (p, 2); if (! (g > 0.001f && g < 24)) check (false, q.name + String (g)); ++n; } check (n > 0, String (n) + " presets del SysEx suenan"); }
    p.applyPreset (p.factory[0]);

    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); ed->addToDesktop (ComponentPeer::windowHasTitleBar); ed->setVisible (true); wait (500);
    shot (*ed, out.getChildFile ("1-brilliant.png"));
    // raton de verdad sobre un mando y un numero
    auto drag = [&] (Component* c, int dx, int dy) { auto src = Desktop::getInstance().getMainMouseSource(); const auto a = c->localPointToGlobal (c->getLocalBounds().getCentre().toFloat()); auto* peer = c->getPeer(); const auto o = peer->globalToLocal (a);
        auto send = [&] (Point<float> q, ModifierKeys m) { peer->handleMouseEvent (MouseInputSource::InputSourceType::mouse, q, m, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis()); wait (30); };
        ignoreUnused (src); send (o, {}); send (o, ModifierKeys::leftButtonModifier); for (int i = 1; i <= 8; ++i) send (o + Point<float> ((float) dx, (float) dy) * (i / 8.0f), ModifierKeys::leftButtonModifier); send (o + Point<float> ((float) dx, (float) dy), {}); };
    { auto* k = find (*ed, "high"); const float a = p.current().rotateHigh; if (k) drag (k, 0, 50); check (k && p.current().rotateHigh < a - 0.02f, "el mando Rotate High responde al raton"); }
    { auto* k = find (*ed, "t3ln"); const auto a = p.current().tap[3][0].level; if (k) drag (k, 40, 0); const auto c = p.current(); check (k && c.tap[3][0].level != a, "el nivel de Early Ref. 1 se arrastra"); check (std::abs (c.tap[3][0].level - c.tap[3][1].level) < 1e-3f, "enlazado: el lado derecho le sigue"); }
    p.applyPreset (p.factory[2]); wait (200); shot (*ed, out.getChildFile ("2-classical.png"));
    for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algRoom && q.p.preEq[0].on) { p.applyPreset (q); break; }
    wait (200); shot (*ed, out.getChildFile ("4-room.png"));
    for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algPlate) { p.applyPreset (q); break; }
    { auto* q = p.apvts.getParameter ("algo"); q->setValueNotifyingHost (q->convertTo0to1 ((float) hole::algPlate)); } wait (200); shot (*ed, out.getChildFile ("5-plate.png"));
    { auto* k = find (*ed, p.tapId (hole::er3, 0, true)); const float a = p.current().tap[hole::er3][0].level; if (k) drag (k, 40, 0); check (k && k->isVisible() && p.current().tap[hole::er3][0].level != a, "Plate: el nivel de Early Ref. 3 se arrastra"); }
    {   // Early Reflection y dobles
        hole::HallParams e; e.algorithm = hole::algEarly; e.tap[hole::pre1][0] = e.tap[hole::pre1][1] = { 400, 1 }; for (int k = 0; k < 8; ++k) for (int i = 0; i < 2; ++i) e.early[k][i] = { 1 + k * 500 + i * 130, 1.0f / (float) (k + 1) };
        p.applyPreset ({ "Early", e }); for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algEarly) { p.applyPreset (q); break; }
        wait (250); shot (*ed, out.getChildFile ("8-early.png")); p.prepareToPlay (48000, 512); check (render (p, 1) > 0.01f, "Early suena");
        auto* k = find (*ed, "eco0_0ln"); const float a0 = p.eco (0, 0, 0, true); if (k) drag (k, -40, 0); check (k && p.eco (0, 0, 0, true) != a0 && p.current().early[0][0].level != a0, "Early: un eco de la lista se arrastra");
        p.getStateInformation (st); { HoleProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); check (std::abs (q.eco (0, 0, 0, true) - p.eco (0, 0, 0, true)) < 0.002f && q.eco (0, 3, 1, false) == p.eco (0, 3, 1, false), "el proyecto guarda la lista de ecos"); }
        hole::HallParams d; d.algorithm = hole::algDual; d.dual.send[0] = d.dual.send[1] = 0.3f; d.dual.slot[0].type = hole::monoDelay1; const char* names[5] { "plate", "gate", "early", "delay1", "delay2" };
        p.applyPreset ({ "Doble", d }); wait (250); bool seen[5] {};
        for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algDual && ! seen[q.p.dual.slot[0].type]) { const int t = q.p.dual.slot[0].type; seen[t] = true; p.applyPreset (q); wait (250); shot (*ed, out.getChildFile ("9-doble-" + String (names[t]) + ".png")); }
        for (int t = 0; t < 5; ++t) { set ("s1type", (float) t); wait (120); p.prepareToPlay (48000, 512); const float g = render (p, 1); check (g >= 0 && g < 24 && p.current().dual.slot[0].type == t, "Reverb 1 de tipo " + String (names[t]) + ": " + String (g, 3)); if (p.imported.empty()) shot (*ed, out.getChildFile ("9-doble-" + String (names[t]) + ".png")); }
        set ("s1type", 3); wait (120); k = find (*ed, "s1t1l"); const float b0 = p.current().dual.slot[0].v[hole::sT1L]; if (k) drag (k, 40, 0); check (k && p.current().dual.slot[0].v[hole::sT1L] != b0, "Doble: el tiempo del Delay se arrastra");
    }
    {   // Gate: un preset del SysEx si lo hay, mandos propios y mutes
        hole::HallParams g; g.algorithm = hole::algGate; for (int i = 0; i < 2; ++i) { g.tap[hole::pre1][i] = { 1200, 1 }; g.tap[hole::crossPre][i] = { 842, 1 }; }
        g.size = 1.8f; g.spread = 0.5f; p.applyPreset ({ "Gate", g }); for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algGate) { p.applyPreset (q); break; }
        wait (200); shot (*ed, out.getChildFile ("6-gate.png"));
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (200); };
        const auto a = p.current(); click ("gdl"); check (p.current().gate.voice[0].reverse != a.gate.voice[0].reverse, "Gate: la direccion cambia");
        auto* k = find (*ed, "gtl"); if (k) drag (k, 40, 0); check (k && k->isVisible() && p.current().gate.voice[0].words != a.gate.voice[0].words, "Gate: el tiempo se arrastra");
        if (auto* c = dynamic_cast<ComboBox*> (find (*ed, "gfr"))) c->setSelectedId (4); wait (100); check (p.current().gate.voice[1].form == hole::envExp2, "Gate: la forma se elige");
        click ("mutee"); click ("mutet"); const auto m = p.current(); check (m.muteEarly && m.muteTail && m.tap[hole::pre1][0].level == a.tap[hole::pre1][0].level, "mutes: se encienden sin tocar niveles");
        wait (200); shot (*ed, out.getChildFile ("7-mutes.png")); p.prepareToPlay (48000, 512); check (render (p, 1) == 0.0f, "los dos mutes: silencio");
        {   // volumen de cada parte: la cola al minimo deja solo las reflexiones, como su mute
            click ("mutee"); click ("mutet"); p.applyPreset (p.factory[0]); auto* kt = find (*ed, "volt"); if (kt) drag (kt, -60, 0); const float v = p.current().volume[1]; check (kt && kt->isShowing() && v < 0.95f && v > 0, "Volumen Cola se arrastra: " + String (v, 3) + (kt && kt->isShowing() ? "" : " oculto"));
            p.applyPreset (p.factory[0]); check (p.current().volume[1] == 1.0f, "cambiar de preset vuelve el volumen a 0 dB"); wait (150); shot (*ed, out.getChildFile ("14-volumenes.png"));
            set ("volt", -60); p.prepareToPlay (48000, 512); const float a2 = render (p, 1); set ("volt", 0); click ("mutet"); p.prepareToPlay (48000, 512); const float b2 = render (p, 1); check (a2 > 0.01f && std::abs (a2 - b2) < 1e-6f, "cola al minimo = Mute Cola"); click ("mutee");
        }
        p.applyPreset (p.factory[1]); check (! p.current().muteEarly && ! p.current().muteTail && render (p, 1) > 0.01f, "cambiar de preset quita los mutes");
    }
    {   // Efectos: cada tipo suena, su panel se ve y sus mandos responden; ecualizador por lados
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (200); };
        p.applyPreset (p.factory[1]); set ("xbrate", 0.5f); click ("pagefx"); const char* first[7] { "", "xbrate", "xbfb", "xbexl", "xbexm", "xbthr", "xbmax" }; const int field[7] { 0, hole::fRate, hole::fFb, hole::fExcL, hole::fExcM, hole::fThresh, hole::fMax };
        for (int t = 1; t < hole::numFxTypes; ++t)
        {
            set ("xbtype", (float) t); wait (200); p.prepareToPlay (48000, 512); const float g = render (p, 1.5); check (g > 0.01f && g < 8, "efecto " + p.fxNames()[t] + ": suena, pico " + String (g, 3));
            auto* k = find (*ed, first[t]); const float a = p.current().fx[1].v[field[t]]; if (k) drag (k, t == 6 || t == 3 ? -60 : 60, 0); check (k && k->isShowing() && p.current().fx[1].v[field[t]] != a, p.fxNames()[t] + ": un mando se arrastra");
            shot (*ed, out.getChildFile ("10-efecto-" + String (t) + ".png"));
        }
        {   // Entrada: abre un gate que con la senal baja no se abria, y no toca el original
            hole::HallParams g; g.algorithm = hole::algEarly; g.direct[0] = g.direct[1] = 1; g.fx[1].type = hole::fxGate; g.fx[1].v[hole::fThresh] = 0.33f; g.fx[1].v[hole::fHyst] = 0.27f; p.applyPreset ({ "Gate", g });
            auto peak = [&] { p.prepareToPlay (48000, 512); float m = 0; MidiBuffer mm; for (int k = 0; k < 60; ++k) { AudioBuffer<float> b (2, 512); for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, 0.15f * std::sin (0.13f * (float) (i + 512 * k))); p.processBlock (b, mm); m = jmax (m, b.getMagnitude (0, 512)); } return m; };
            set ("ingain", 0); const float a = peak(); wait (100); shot (*ed, out.getChildFile ("12-gate-cerrado.png")); set ("ingain", 12); const float c = peak(); wait (100); shot (*ed, out.getChildFile ("13-gate-abierto.png")); check (a == 0.0f && c > 0.5f, "Entrada: con +12 dB el gate se abre, pico " + String (c, 3)); set ("ingain", 0);
        }
        set ("xbtype", 0); click ("pageeq"); click ("eqlinkbtn"); check (p.apvts.getRawParameterValue ("eqlink")->load() < 0.5f, "EQ: los lados se separan"); click ("eqsidebtn");
        auto* k = find (*ed, "eqbdr"); const auto a = p.current(); if (k) drag (k, 0, -40); const auto c = p.current(); check (k && k->isShowing() && c.eq[1].bassDb > a.eq[1].bassDb + 0.5f && c.eq[0].bassDb == a.eq[0].bassDb, "EQ: el lado derecho se mueve solo"); wait (100); shot (*ed, out.getChildFile ("11-eq-lado-r.png"));
        p.getStateInformation (st); { HoleProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); check (std::abs (q.current().eq[1].bassDb - c.eq[1].bassDb) < 0.06f, "el proyecto guarda el ecualizador de cada lado"); }
        click ("eqlinkbtn"); p.applyPreset (p.factory[0]);
    }
    {   // Presets del usuario
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (250); }; auto* he = dynamic_cast<HoleEditor*> (ed.get());
        auto* box = dynamic_cast<TextEditor*> (find (*ed, "nombre")); auto* list = dynamic_cast<ComboBox*> (find (*ed, "presets"));
        p.applyPreset (p.own[33]); wait (300); check (! p.edited() && list->getText() == p.own[33].name, "recien elegido: " + list->getText()); shot (*ed, out.getChildFile ("15-gigante.png"));
        set ("time", 7.7f); set ("mix", 40); p.setEco (0, 2, 1, true, 0.25f); wait (400); check (p.edited() && list->getText().endsWith ("*"), "al mover algo aparece el asterisco");
        click ("guardar"); check (box && box->isShowing() && ! list->isShowing(), "guardar uno de fabrica pide nombre"); box->setText (String::fromUTF8 ("Mi caverna: ñ/1")); shot (*ed, out.getChildFile ("16-guardar.png")); click ("guardar");
        const auto n = p.presetName; check (p.presetIsUser && ! p.edited() && p.userPresets().contains (n) && list->isShowing() && list->getText() == n, "guardado como: " + n);
        p.applyPreset (p.factory[0]); set ("mix", 80); check (p.loadUser (n) && std::abs (p.current().time - 7.7f) < 0.02f && std::abs (p.eco (0, 2, 1, true) - 0.25f) < 0.001f && ! p.edited(), "se vuelve a abrir igual"); check (std::abs (p.apvts.getRawParameterValue ("mix")->load() - 40) < 0.1f, "un preset guarda la mezcla");
        click ("lockmix"); set ("mix", 70); p.loadUser (n); check (p.locked (HoleProcessor::lockMix) && std::abs (p.apvts.getRawParameterValue ("mix")->load() - 70) < 0.1f && ! p.edited(), "con candado, la mezcla no cambia");
        p.applyPreset (p.factory[0]); check (std::abs (p.apvts.getRawParameterValue ("mix")->load() - 70) < 0.1f, "con candado, tampoco con los de fabrica"); shot (*ed, out.getChildFile ("19-candado.png"));
        click ("lockmix"); p.applyPreset (p.factory[0]); check (! p.locked (HoleProcessor::lockMix) && std::abs (p.apvts.getRawParameterValue ("mix")->load() - 100) < 0.1f, "sin candado, el de fabrica la pone al 100 %");
        set ("delay", 9); p.loadUser (n); check (std::abs (p.apvts.getRawParameterValue ("delay")->load() - 2.807f) < 0.01f, "el retraso va con el preset"); set ("mix", 100);
        set ("time", 3.3f); click ("guardar"); p.applyPreset (p.factory[0]); p.loadUser (n); check (std::abs (p.current().time - 3.3f) < 0.02f, "guardar encima de uno mio lo actualiza");
        list->showPopup(); wait (300); { auto& d = Desktop::getInstance(); if (auto* m = d.getComponent (d.getNumComponents() - 1); m != ed.get()) shot (*m, out.getChildFile ("18-menu.png")); } PopupMenu::dismissAllActiveMenus(); wait (200);
        he->action (HoleEditor::doRename); wait (150); box->setText ("Otro nombre"); click ("guardar"); check (p.presetName == "Otro nombre" && p.userPresets().size() == 1 && p.userPresets()[0] == "Otro nombre", "cambiar el nombre");
        he->action (HoleEditor::doSaveAs); wait (100); box->setText (""); click ("guardar"); check (box->isShowing(), "sin nombre no guarda"); box->setText ("Segundo"); click ("guardar"); he->action (HoleEditor::doSaveAs); wait (100); box->setText ("otro nombre"); set ("time", 9); click ("guardar"); check (box->isShowing(), "avisa antes de sustituir otro"); click ("mas"); check (! box->isShowing() && p.presetName == "Segundo", "cancelar lo deja como estaba");
        p.getStateInformation (st); { HoleProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); check (q.presetIsUser && q.presetName == "Segundo" && q.edited(), "el proyecto recuerda que preset era y que estaba cambiado"); }
        he->action (HoleEditor::doRemove); wait (100); shot (*ed, out.getChildFile ("17-borrar.png")); click ("guardar"); check (p.userPresets().size() == 1 && ! p.presetIsUser, "borrar");
        p.applyPreset (p.own[0]); std::unique_ptr<AudioProcessorEditor> ed2 (p.createEditor()); ed2->addToDesktop (0); ed2->setVisible (true); wait (200); if (auto* b = dynamic_cast<Button*> (find (*ed2, "siguiente"))) b->triggerClick(); wait (200); check (p.presetName == p.own[1].name, "la flecha pasa al siguiente: " + p.presetName);
        { const File bad1 = HoleProcessor::userFile ("roto"); bad1.replaceWithText ("<PRESETTHEHOLE"); check (! p.loadUser ("roto"), "un preset roto no se abre ni rompe nada"); }
        sandbox.deleteRecursively();
    }
    {   // Color: COLOR, Feedback, Infinite y Freeze
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (250); };
        p.applyPreset (p.own[9]); click ("tabcolor"); auto* kc = find (*ed, "color"); check (kc && kc->isShowing() && ! find (*ed, "eqbh")->isShowing(), "la pestana Color se abre");
        set ("color", 60); set ("move", 40); set ("fb", 50); set ("shim", 30); click ("infinitebtn"); wait (300); shot (*ed, out.getChildFile ("20-color.png"));
        const auto c = p.current(); check (std::abs (c.color - 0.6f) < 0.001f && std::abs (c.feedback - 0.5f) < 0.001f && c.infinite, "Color: los mandos llegan al motor");
        p.prepareToPlay (48000, 512); const float r1 = render (p, 1); check (std::isfinite (r1) && r1 > 0.001f, "Color: suena " + String (r1, 3));
        p.applyPreset (p.factory[0]); const auto d = p.current(); check (d.color == 0 && d.feedback == 0 && ! d.infinite && ! d.freeze, "los presets del hardware los dejan a 0");
        click ("tabpost"); check (find (*ed, "eqbh")->isShowing() && ! kc->isShowing(), "volver a Despues");
    }
    {   // Muelle
        size_t i = 0; while (i < p.own.size() && p.own[i].p.algorithm != hole::algSpring) ++i;
        check (i < p.own.size(), "hay presets de Muelle"); p.applyPreset (p.own[i]); wait (300);
        auto* kd = find (*ed, "sdrive"); check (kd && kd->isShowing() && ! find (*ed, "time")->isShowing(), "Muelle: se ven sus mandos");
        shot (*ed, out.getChildFile ("21-muelle.png")); p.prepareToPlay (48000, 512); const float g = render (p, 2); check (g > 0.01f && g < 4, "Muelle: suena " + String (g, 3));
        set ("sdrive", 9); const auto c = p.current(); check (c.algorithm == hole::algSpring && std::abs (c.spring.drive - 9) < 0.01f, "Muelle: el Empuje llega al motor");
        auto* wb = dynamic_cast<Button*> (find (*ed, "swhisbtn")); check (wb && wb->isShowing() && ! p.current().spring.whistle, "Muelle: Silbidos, apagados de salida");
        if (wb) wb->triggerClick(); wait (250); check (p.current().spring.whistle, "Muelle: Silbidos se encienden"); shot (*ed, out.getChildFile ("22-silbidos.png"));
        set ("sdrive", 4);
    }
    {   // Pestaña M/S con el Ancho; Difuminar en la Inversa
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (250); };
        p.applyPreset (p.factory[1]); click ("tabpost"); click ("pageeq"); auto* wk = find (*ed, "width"); check (wk && ! wk->isShowing(), "Ancho ya no esta en el EQ");
        click ("tabms"); check (wk->isShowing() && ! find (*ed, "eqbh")->isShowing() && ! find (*ed, "pageeq")->isShowing() && ! find (*ed, "eqlinkbtn")->isShowing(), "la pestana M/S se abre, solo con Ancho");
        auto sides = [&] (float w) { set ("width", w); p.prepareToPlay (48000, 512); AudioBuffer<float> b (2, 512); MidiBuffer m; double e = 0; for (int k = 0; k < 150; ++k) { b.clear(); if (k == 0) b.setSample (0, 0, 1); p.processBlock (b, m); for (int i = 0; i < 512; ++i) { const double d = b.getSample (0, i) - b.getSample (1, i); e += d * d; } } return e; };
        const double s1 = sides (100), s0 = sides (0), s2 = sides (200); check (s1 > 1e-6 && s0 < 1e-9 * s1 && std::abs (s2 / s1 - 4) < 0.05, "Ancho: 0 % mono, 200 % los lados el doble " + String (s2 / s1, 3));
        set ("width", 140); wait (150); shot (*ed, out.getChildFile ("25-ms.png"));
        p.applyPreset (p.factory[1]); check (std::abs (p.apvts.getRawParameterValue ("width")->load() - 100) < 0.01f, "Ancho: un preset de dentro lo deja al 100 %");
        click ("tabinv"); auto* bb = dynamic_cast<Button*> (find (*ed, "blurbtn")); check (bb && bb->isShowing(), "Inversa: boton Difuminar"); click ("blurbtn");
        check (p.apvts.getRawParameterValue ("invblur")->load() > 0.5f, "Difuminar se enciende"); click ("blurbtn"); click ("tabpost");
        size_t t = 0; while (t < p.own.size() && p.own[t].family != "Tadeo") ++t; check (t + 4 == p.own.size(), "familia Tadeo con 4");
        if (t < p.own.size()) { p.applyPreset (p.own[t + 2]); check (p.own[t + 2].name == juce::String::fromUTF8 ("Tensi\xc3\xb3n") && std::abs (p.apvts.getRawParameterValue ("vole")->load() + 12.4f) < 0.1f, "Tension trae las reflexiones a -12,4 dB"); }
    }
    {   // Turbo: delay con feedback delante de la reverb
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (250); };
        check (p.getParameters().size() <= 480, "caben todos los mandos: " + String (p.getParameters().size()));
        p.applyPreset (p.factory[1]); click ("tabturbo"); auto* kt = find (*ed, "turbot"); check (kt && kt->isShowing() && ! find (*ed, "eqbh")->isShowing() && ! find (*ed, "invtime")->isShowing(), "la pestana Turbo se abre");
        check (! p.current().turbo, "Turbo: apagado en los presets del hardware");
        click ("turbobtn"); set ("turbot", 80); set ("turbofb", 85); wait (200); const auto c = p.current(); check (c.turbo && std::abs (c.turboMs - 80) < 0.1f && std::abs (c.turboFb - 0.85f) < 0.001f, "Turbo: los mandos llegan al motor");
        p.prepareToPlay (48000, 512); double late = 0; const float g = render (p, 4, &late); check (g > 0.01f && g < 30, "Turbo: suena " + String (g, 3)); shot (*ed, out.getChildFile ("24-turbo.png"));
        p.applyPreset (p.factory[1]); check (! p.current().turbo, "Turbo: un preset del hardware lo apaga"); click ("tabpost");
    }
    {   // Inversa: la reverb dada la vuelta, con el retraso avisado al DAW
        auto click = [&] (const char* id) { if (auto* b = dynamic_cast<Button*> (find (*ed, id))) b->triggerClick(); wait (250); };
        p.applyPreset (p.factory[1]); click ("tabinv"); auto* kt = find (*ed, "invtime"); check (kt && kt->isShowing() && ! find (*ed, "eqbh")->isShowing() && ! find (*ed, "color")->isShowing(), "la pestana Inversa se abre");
        check (p.getLatencySamples() == 0, "apagada: sin retraso");
        click ("invbtn"); set ("invtime", 1.5f); set ("invnorm", -60); wait (600);
        check (p.getLatencySamples() == hole::Reverb::latencyFor (1.5f, 48000), "encendida: el DAW sabe el retraso (" + String (p.getLatencySamples()) + ")");
        p.prepareToPlay (48000, 512); check (p.getLatencySamples() == hole::Reverb::latencyFor (1.5f, 48000), "al preparar ya esta lista");
        set ("mix", 50);
        {   // un golpe: la reverb al reves crece antes del original y el original llega justo en el retraso
            const int L = p.getLatencySamples(), n = L + 48000; AudioBuffer<float> b (2, n); b.clear(); b.setSample (0, 0, 1); b.setSample (1, 0, 1); MidiBuffer m;
            for (int i = 0; i < n; i += 512) { AudioBuffer<float> c (b.getArrayOfWritePointers(), 2, i, jmin (512, n - i)); p.processBlock (c, m); }
            const float atL = b.getSample (0, L); float before = 0, swell = 0; for (int i = 0; i < L - 48000 * 2; ++i) before = jmax (before, std::abs (b.getSample (0, i))); for (int i = L - 4800; i < L - 50; ++i) swell = jmax (swell, std::abs (b.getSample (0, i)));
            check (atL > 0.45f && before < 1e-6f && swell > 0.002f, "Inversa: crece antes del original, que llega en su sitio (" + String (atL, 3) + ", " + String (swell, 4) + ")"); }
        set ("mix", 100); shot (*ed, out.getChildFile ("23-inversa.png"));
        p.applyPreset (p.own[3]); check (p.apvts.getRawParameterValue ("inv")->load() > 0.5f, "Inversa: sigue encendida al cambiar de preset");
        click ("invbtn"); wait (300); p.prepareToPlay (48000, 512); check (p.getLatencySamples() == 0, "apagada otra vez: sin retraso");
        click ("tabpost");
    }
    ed->setSize (812, 504); wait (200); shot (*ed, out.getChildFile ("3-pequena.png"));
    ed.reset(); std::cout << (bad ? "FALLOS: " + String (bad) : String ("Todo bien")) << std::endl; return bad ? 1 : 0;
}
