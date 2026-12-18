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
        b.clear(); if (k < 20) for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, r.nextFloat() * 0.4f - 0.2f);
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
    HoleProcessor p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
    for (auto& f : p.factory) { p.applyPreset (f); p.prepareToPlay (48000, 512); double l; const float g = render (p, 3, &l); check (g > 0.01f && g < 4, f.name + ": suena, pico " + String (g, 3)); check (l < 0.9, f.name + ": se apaga"); }
    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mix", 0); p.prepareToPlay (48000, 512);
    { AudioBuffer<float> b (2, 512); MidiBuffer m; b.clear(); b.setSample (0, 100, 1); p.processBlock (b, m); check (b.getSample (0, 100) == 1.0f, "mezcla 0: el original pasa intacto y sin retraso"); }
    set ("mix", 100);
    for (double fs : { 44100.0, 96000.0 }) { p.prepareToPlay (fs, 512); check (render (p, 1) > 0.01f, "suena a " + String (fs)); }
    p.prepareToPlay (48000, 512);

    MemoryBlock st; set ("time", 4.2f); p.getStateInformation (st); { HoleProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); check (std::abs (q.current().time - 4.2f) < 0.02f && q.presetName == p.presetName, "el proyecto guarda y recupera los ajustes"); }
    String msg; { const File f = out.getChildFile ("malo.syx"); f.replaceWithText ("hola"); const bool r = p.loadSysex (f, msg); check (! r, "SysEx equivocado: " + msg); f.deleteFile(); }
    if (argc > 2) { const bool r = p.loadSysex (File (String (argv[2])), msg); check (r, "SysEx real: " + msg); int n = 0; for (auto& q : p.imported) if (q.usable) { p.applyPreset (q); p.prepareToPlay (48000, 512); const float g = render (p, 2); if (! (g > 0.001f && g < 8)) check (false, q.name + String (g)); ++n; } check (n > 0, String (n) + " presets del SysEx suenan"); }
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
    for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algRoom && q.p.preEq.on) { p.applyPreset (q); break; }
    wait (200); shot (*ed, out.getChildFile ("4-room.png"));
    for (auto& q : p.imported) if (q.usable && q.p.algorithm == hole::algPlate) { p.applyPreset (q); break; }
    { auto* q = p.apvts.getParameter ("algo"); q->setValueNotifyingHost (1.0f); } wait (200); shot (*ed, out.getChildFile ("5-plate.png"));
    { auto* k = find (*ed, p.tapId (hole::er3, 0, true)); const float a = p.current().tap[hole::er3][0].level; if (k) drag (k, 40, 0); check (k && k->isVisible() && p.current().tap[hole::er3][0].level != a, "Plate: el nivel de Early Ref. 3 se arrastra"); }
    ed->setSize (812, 504); wait (200); shot (*ed, out.getChildFile ("3-pequena.png"));
    ed.reset(); std::cout << (bad ? "FALLOS: " + String (bad) : String ("Todo bien")) << std::endl; return bad ? 1 : 0;
}
