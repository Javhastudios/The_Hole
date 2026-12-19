#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static String comma (double v, int dec) { return String (v, dec).replaceCharacter ('.', ','); }
static double parse (const String& t) { return t.replaceCharacter (',', '.').retainCharacters ("-0123456789.").getDoubleValue(); }
static const char* const tapNames[hole::numTaps] { "Predelay 1", "Predelay 2", "Cross/Center Predelay", "Early Ref. 1", "Early Ref. 2", "2nd Early Ref.", "Cross Early Ref.", "Early Ref. 3", "2nd Predelay", "2nd Cross Predelay" };

AudioProcessorValueTreeState::ParameterLayout HoleProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l] (const String& id, const String& name, NormalisableRange<float> r, float def, std::function<String (float)> text, std::function<float (const String&)> from = {})
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, r, def, AudioParameterFloatAttributes()
            .withStringFromValueFunction ([text] (float v, int) { return text (v); })
            .withValueFromStringFunction ([from] (const String& t) { return from ? from (t) : (float) parse (t); })));
    };
    auto lin = [] (float a, float b, float st) { return NormalisableRange<float> (a, b, st); };
    auto logR = [] (float a, float b, float q)
    {
        return NormalisableRange<float> (a, b, [] (float x, float y, float v) { return x * std::pow (y / x, v); }, [] (float x, float y, float v) { return std::log (v / x) / std::log (y / x); },
                                         [q] (float x, float y, float v) { return jlimit (x, y, std::round (v / q) * q); });
    };
    auto ms = [] (float v) { return comma (v, 2) + " ms"; };
    auto pct = [] (float v) { return comma (v, 1) + " %"; };
    auto hzT = [] (float v) { return v < 1000 ? String (roundToInt (v)) + " Hz" : comma (v / 1000, 2) + " kHz"; };
    auto hzF = [] (const String& t) { return (float) (parse (t) * (t.containsIgnoreCase ("k") ? 1000 : 1)); };
    auto db = [] (float v) { return (v > 0 ? "+" : "") + comma (v, 1) + " dB"; };
    const auto words = NormalisableRange<float> (0.025f, 819.175f, 0.025f, 0.4f);

    const auto init = hole::factoryHalls()[1].p;   // Standard Large Hall
    add ("mix", "Mezcla", lin (0, 100, 1), 100, [] (float v) { return String (roundToInt (v)) + " %"; });
    add ("gain", "Salida", lin (-24, 24, 0.1f), 0, db);
    for (int s = 0; s < 2; ++s) add (s ? "revr" : "revl", String ("Reverb Level ") + (s ? "R" : "L"), lin (-100, 100, 0.1f), 100, pct);
    add ("time", "Reverb Time", logR (0.12f, 99, 0.01f), init.time, [] (float v) { return comma (v, v < 10 ? 2 : 1) + " s"; });
    add ("scale", "Time Scale", lin (10, 200, 1), 100, [] (float v) { return String (roundToInt (v)) + " %"; });
    auto k3 = [] (float v) { return comma (v, 3); }; auto k2 = [] (float v) { return comma (v, 2); };
    add ("presence", "Presence", lin (0.004f, 1, 0.001f), init.presence, k3);
    add ("high", "Rotate High", lin (0.004f, 1, 0.001f), init.rotateHigh, k3);
    add ("basshz", "Rotate Bass Freq", logR (25, 6300, 1), init.rotateBassHz, hzT, hzF);
    add ("bassdb", "Rotate Bass Level", lin (-12, 6, 0.1f), init.rotateBassDb, db);
    add ("spread", "Spread", lin (0.5f, 2.5f, 0.1f), 1, k2);
    add ("size", "Size", lin (0.5f, 2.5f, 0.1f), 1, k2);
    for (int t = 0; t < hole::numTaps; ++t)
        for (int s = 0; s < 2; ++s)
        {
            const String n = String (tapNames[t]) + (s ? " R " : " L ");
            add (tapId (t, s, false), n + "Time", words, (float) init.tap[t][s].words * 0.025f, ms);
            add (tapId (t, s, true), n + "Level", lin (-100, 100, 0.1f), init.tap[t][s].level * 100, pct);
        }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID ("algo", 1), "Tipo", StringArray { "Hall", "Room", "Plate", "Gate" }, 0));
    static const char* const voiceNames[3] { "L", "R", "Center" };
    for (int v = 0; v < 3; ++v)
    {
        const String n = String (" ") + voiceNames[v];
        add (gateId (v, 't'), "Gate Time" + n, NormalisableRange<float> (0.025f, 409.575f, 0.025f, 0.5f), 120, ms);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID (gateId (v, 'f'), 1), "Envelope Form" + n, StringArray { "Linear 1", "Linear 2", "Exp. 1", "Exp. 2" }, 1));
        l.add (std::make_unique<AudioParameterBool> (ParameterID (gateId (v, 'd'), 1), "Envelope Reverse" + n, false));
        add (gateId (v, 'e'), "Envelope Time" + n, logR (0.01f, 99.99f, 0.01f), 99.99f, [] (float x) { return comma (x, 2) + " s"; });
    }
    for (int s = 0; s < 2; ++s) add (s ? "gor" : "gol", String ("Center Output ") + (s ? "R" : "L"), lin (-100, 100, 0.1f), 20, pct);
    add ("grel", "Release Form", lin (5, 100, 5), 50, [] (float v) { return String (roundToInt (v)); });
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("mutee", 1), "Mute Reflexiones", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("mutet", 1), "Mute Cola", false));
    for (int k = 0; k < 2; ++k)
    {
        const String i = k ? "pre" : "eq", n = k ? "Pre EQ" : "EQ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID (i, 1), n, false));
        add (i + "bh", n + " Bass Freq", logR (16, 6300, 1), 500, hzT, hzF); add (i + "bd", n + " Bass Level", lin (-12, 12, 0.1f), 0, db);
        add (i + "mh", n + " Mid Freq", logR (63, 18000, 1), 1000, hzT, hzF); add (i + "md", n + " Mid Level", lin (-12, 12, 0.1f), 0, db); add (i + "mq", n + " Mid Q", logR (0.267f, 34.62f, 0.001f), 1.414f, k2);
        add (i + "th", n + " Treble Freq", logR (400, 18000, 1), 4000, hzT, hzF); add (i + "td", n + " Treble Level", lin (-12, 12, 0.1f), 0, db);
    }
    return l;
}

HoleProcessor::HoleProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo()).withOutput ("Output", AudioChannelSet::stereo())),
      apvts (*this, nullptr, "THEHOLE", layout())
{
    for (auto& h : hole::factoryHalls()) factory.push_back ({ h.name, h.p });
    presetName = factory[1].name;
    auto g = [this] (const String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); all[numAll++] = p; return p; };
    revL = g ("revl"); revR = g ("revr"); time = g ("time"); scale = g ("scale"); presence = g ("presence"); high = g ("high"); bassHz = g ("basshz"); bassDb = g ("bassdb");
    spread = g ("spread"); size = g ("size"); eqOn = g ("eq"); eqBH = g ("eqbh"); eqBD = g ("eqbd"); eqMH = g ("eqmh"); eqMD = g ("eqmd"); eqMQ = g ("eqmq"); eqTH = g ("eqth"); eqTD = g ("eqtd");
    algo = g ("algo"); preOn = g ("pre"); preBH = g ("prebh"); preBD = g ("prebd"); preMH = g ("premh"); preMD = g ("premd"); preMQ = g ("premq"); preTH = g ("preth"); preTD = g ("pretd");
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) taps[(size_t) (t * 4 + s * 2 + k)] = g (tapId (t, s, k == 1));
    for (int v = 0; v < 3; ++v) for (int k = 0; k < 4; ++k) gateV[(size_t) (v * 4 + k)] = g (gateId (v, "tfde"[k]));
    gOutL = g ("gol"); gOutR = g ("gor"); gRel = g ("grel"); muteE = g ("mutee"); muteT = g ("mutet");
    mix = apvts.getRawParameterValue ("mix"); gain = apvts.getRawParameterValue ("gain");
}

hole::HallParams HoleProcessor::current() const
{
    hole::HallParams p;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s)
        p.tap[t][s] = { roundToInt (taps[(size_t) (t * 4 + s * 2)]->load() * 40.0f), taps[(size_t) (t * 4 + s * 2 + 1)]->load() * 0.01f };
    p.reverbLevel[0] = *revL * 0.01f; p.reverbLevel[1] = *revR * 0.01f;
    p.time = *time; p.timeScale = *scale * 0.01f; p.presence = *presence; p.rotateHigh = *high; p.rotateBassHz = *bassHz; p.rotateBassDb = *bassDb; p.spread = *spread; p.size = *size;
    p.eq = { *eqOn > 0.5f, *eqBH, *eqBD, *eqMH, *eqMD, *eqMQ, *eqTH, *eqTD };
    p.preEq = { *preOn > 0.5f, *preBH, *preBD, *preMH, *preMD, *preMQ, *preTH, *preTD };
    p.algorithm = roundToInt (algo->load());
    p.spread = jmin (hole::maxSpread (p.algorithm), p.spread); p.size = jmin (hole::maxSize (p.algorithm), p.size);
    for (size_t v = 0; v < 3; ++v) p.gate.voice[v] = { roundToInt (gateV[v * 4]->load() * 40.0f), roundToInt (gateV[v * 4 + 1]->load()), gateV[v * 4 + 2]->load() > 0.5f, gateV[v * 4 + 3]->load() };
    p.gate.center[0] = *gOutL * 0.01f; p.gate.center[1] = *gOutR * 0.01f; p.gate.release = *gRel;
    p.muteEarly = *muteE > 0.5f; p.muteTail = *muteT > 0.5f;
    return p;
}

void HoleProcessor::prepareToPlay (double fs, int block)
{
    reverb.prepare (fs); reverb.hall.setNow (current());
    for (size_t i = 0; i < numAll; ++i) last[i] = all[i]->load();
    tmp.setSize (4, jmax (block, 64));
    wetS.reset (fs, 0.02); dryS.reset (fs, 0.02);
    wetS.setCurrentAndTargetValue (*mix * 0.01f * Decibels::decibelsToGain (gain->load())); dryS.setCurrentAndTargetValue (1 - *mix * 0.01f);
}

void HoleProcessor::reset() { reverb.reset(); }

bool HoleProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto i = b.getMainInputChannelSet(), o = b.getMainOutputChannelSet();
    return o == AudioChannelSet::stereo() && (i == AudioChannelSet::stereo() || i == AudioChannelSet::mono());
}

void HoleProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)
{
    ScopedNoDenormals nd;
    bool changed = false;
    for (size_t i = 0; i < numAll; ++i) { const float v = all[i]->load(); if (v != last[i]) { last[i] = v; changed = true; } }
    if (changed) reverb.hall.set (current());
    const float m = *mix * 0.01f;
    wetS.setTargetValue (m * Decibels::decibelsToGain (gain->load())); dryS.setTargetValue (1 - m);

    const int n = b.getNumSamples(), cap = tmp.getNumSamples();
    const bool mono = getMainBusNumInputChannels() < 2;
    if (mono) b.copyFrom (1, 0, b, 0, 0, n);
    for (int pos = 0; pos < n; pos += cap)
    {
        const int k = jmin (cap, n - pos);
        for (int c = 0; c < 2; ++c) tmp.copyFrom (c, 0, b, c, pos, k);
        reverb.process (tmp.getReadPointer (0), tmp.getReadPointer (1), tmp.getWritePointer (2), tmp.getWritePointer (3), k);
        for (int i = 0; i < k; ++i)
        {
            const float w = wetS.getNextValue(), d = dryS.getNextValue();
            for (int c = 0; c < 2; ++c) b.setSample (c, pos + i, d * tmp.getSample (c, i) + w * tmp.getSample (c + 2, i));
        }
    }
    for (int c = 0; c < 2; ++c) meter[c].store (jmax (meter[c].load() * 0.9f, b.getMagnitude (c, 0, n)));
}

double HoleProcessor::getTailLengthSeconds() const { if (roundToInt (algo->load()) == hole::algGate) return 3.0; return jmin (99.0, (double) time->load() * 1.3 + 1.0); }

void HoleProcessor::setParam (const String& id, float v)
{
    if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
}

void HoleProcessor::applyPreset (const Preset& q)
{
    if (! q.usable) return;
    const auto& p = q.p;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) { setParam (tapId (t, s, false), (float) p.tap[t][s].words * 0.025f); setParam (tapId (t, s, true), p.tap[t][s].level * 100); }
    setParam ("revl", p.reverbLevel[0] * 100); setParam ("revr", p.reverbLevel[1] * 100); setParam ("time", p.time); setParam ("scale", p.timeScale * 100);
    setParam ("presence", p.presence); setParam ("high", p.rotateHigh); setParam ("basshz", p.rotateBassHz); setParam ("bassdb", p.rotateBassDb); setParam ("spread", p.spread); setParam ("size", p.size);
    setParam ("algo", (float) p.algorithm);
    if (p.algorithm == hole::algGate)
    {
        for (int v = 0; v < 3; ++v)
        {
            const auto& q2 = p.gate.voice[v];
            setParam (gateId (v, 't'), (float) q2.words * 0.025f); setParam (gateId (v, 'f'), (float) q2.form); setParam (gateId (v, 'd'), q2.reverse ? 1.0f : 0.0f); setParam (gateId (v, 'e'), q2.seconds);
        }
        setParam ("gol", p.gate.center[0] * 100); setParam ("gor", p.gate.center[1] * 100); setParam ("grel", p.gate.release);
    }
    // los mutes no son del preset: se quedan como esten
    for (int k = 0; k < 2; ++k)
    {
        const String i = k ? "pre" : "eq"; const auto& e = k ? p.preEq : p.eq;
        setParam (i, e.on ? 1.0f : 0.0f); setParam (i + "bh", e.bassHz); setParam (i + "bd", e.bassDb); setParam (i + "mh", e.midHz); setParam (i + "md", e.midDb); setParam (i + "mq", e.midQ);
        setParam (i + "th", e.trebleHz); setParam (i + "td", e.trebleDb);
    }
    presetName = q.name;
}

bool HoleProcessor::loadSysex (const File& f, String& message)
{
    MemoryBlock m;
    if (f.getSize() > 8 * 1024 * 1024 || ! f.loadFileAsData (m)) { message = "No se puede leer el archivo."; return false; }
    const auto r = sysex::read (static_cast<const uint8_t*> (m.getData()), m.getSize());
    if (r.empty()) { message = u8 ("No hay presets de la Sony DPS-R7 en ese archivo."); return false; }
    std::vector<Preset> v; int halls = 0;
    for (auto& q : r) { v.push_back ({ String (q.name), q.p, q.ready, q.otherEffects }); halls += q.ready ? 1 : 0; }
    imported = std::move (v); importedFrom = f.getFileNameWithoutExtension();
    message = String (r.size()) + " presets, " + String (halls) + u8 (" de tipo Hall, Room, Plate o Gate. Los demás esperan a su algoritmo.");
    return true;
}

void HoleProcessor::restoreSysex()
{
    auto files = sysexFolder().findChildFiles (File::findFiles, false, "*.syx");
    if (files.isEmpty() || ! imported.empty()) return;
    File last = files[0]; for (auto& f : files) if (f.getLastModificationTime() > last.getLastModificationTime()) last = f;
    String m; loadSysex (last, m);
}

void HoleProcessor::getStateInformation (MemoryBlock& d)
{
    auto s = apvts.copyState(); s.setProperty ("preset", presetName, nullptr);
    if (auto x = s.createXml()) copyXmlToBinary (*x, d);
}

void HoleProcessor::setStateInformation (const void* d, int n)
{
    if (auto x = getXmlFromBinary (d, n)) if (x->hasTagName (apvts.state.getType()))
    {
        auto t = ValueTree::fromXml (*x); presetName = t.getProperty ("preset", "").toString(); apvts.replaceState (t);
    }
}

AudioProcessorEditor* HoleProcessor::createEditor() { return new HoleEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HoleProcessor(); }
