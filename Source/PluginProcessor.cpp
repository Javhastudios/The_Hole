#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
static String u8 (const char* s) { return String::fromUTF8 (s); }
static String comma (double v, int dec) { return String (v, dec).replaceCharacter ('.', ','); }
static double parse (const String& t) { return t.replaceCharacter (',', '.').retainCharacters ("-0123456789.").getDoubleValue(); }
static const char* const eqFields[7] { "bh", "bd", "mh", "md", "mq", "th", "td" };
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
    add ("ingain", "Entrada", lin (-24, 24, 0.1f), 0, db);
    add ("delay", "Retraso", lin (2.4f, 11, 0.01f), 2.807f, [] (float v) { return comma (v, 2) + " ms"; });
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
    l.add (std::make_unique<AudioParameterChoice> (ParameterID ("algo", 1), "Tipo", StringArray { "Hall", "Room", "Plate", "Gate", "Early Reflection", "Doble", "Muelle" }, 0));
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
    // Muelle (propio): Empuje como el Input de la unidad medida; Duracion y Brillo, de salida los suyos
    add ("sdrive", "Empuje", lin (1, 10, 0.1f), 4, [] (float v) { return comma (v, 1); });
    add ("stime", u8 ("Duración del muelle"), logR (0.5f, 10, 0.01f), 2.7f, [] (float v) { return comma (v, 2) + " s"; });
    add ("stone", "Brillo del muelle", lin (-100, 100, 1), 0, [] (float v) { const int n = roundToInt (v); return (n > 0 ? "+" : "") + String (n) + " %"; });
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("swhis", 1), "Silbidos del muelle", false));
    add ("width", "Ancho", lin (0, 200, 0.1f), 100, pct);      // propio: lados de la reverb, de mono al doble
    // Turbo (propio, truco del usuario): delay limpio con mucho feedback delante de la reverb
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("turbo", 1), "Turbo", false));
    add ("turbot", "Turbo Tiempo", NormalisableRange<float> (1, hole::Turbo::kMaxMs, 0.1f, 0.35f), 50, [] (float v) { return v < 100 ? comma (v, 1) + " ms" : String (roundToInt (v)) + " ms"; });
    add ("turbofb", "Turbo Feedback", lin (0, 99.5f, 0.1f), 90, pct);
    add ("turboamt", "Turbo Cantidad", lin (0, 100, 0.1f), 100, pct);
    // Inversa (propia): la reverb dada la vuelta, que crece antes del sonido. Retrasa todo lo que dure la subida
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("inv", 1), "Inversa", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("invblur", 1), "Inversa Difuminar", false));
    add ("invtime", "Inversa Subida", NormalisableRange<float> (hole::kRevMin, hole::kRevMax, 0.01f, 0.6f), 2, [] (float v) { return comma (v, 2) + " s"; });
    add ("invnorm", "Inversa Reverb normal", NormalisableRange<float> (-60, 6, 0.1f, 2.6f), -60, [db] (float v) { return v <= -59.95f ? String ("-inf") : db (v); }, [] (const String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : (float) parse (t); });
    add ("grel", "Release Form", lin (5, 100, 5), 50, [] (float v) { return String (roundToInt (v)); });
    for (int s = 0; s < 2; ++s)
    {
        const String e = s ? "r" : "l", n = s ? " R" : " L";
        add ("pan" + e, "Input Pan" + n, lin (0, 100, 0.1f), 0, pct); add ("dir" + e, "Direct Level" + n, lin (-100, 100, 0.1f), 0, pct);
        add ("snd" + e, "Rev 1 Send" + n, lin (-100, 100, 0.1f), 25, pct); add ("out" + e, "Rev 1 Output" + n, lin (-100, 100, 0.1f), 100, pct);
    }
    add ("ersend", "Early CH1 to CH2", lin (-100, 100, 0.1f), 0, pct);
    for (int q = 0; q < 2; ++q)
    {
        const String pre = "Rev " + String (q + 1) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID ("s" + String (q + 1) + "type", 1), pre + "Type", StringArray { "Plate", "Gate", "Early Reflection", "Delay 1", "Delay 2" }, q == 0 ? 3 : 0));
        for (int f = 0; f < hole::numSlotFields; ++f)
        {
            const auto& i = hole::fieldInfo (f); const String id = slotId (q, f), n = pre + i.name; const float k = slotScale (f);
            switch (i.unit)
            {
                case 't': add (id, n, NormalisableRange<float> (i.lo * k, i.hi * k, 0.025f, 0.4f), i.def * k, ms); break;
                case '%': add (id, n, lin (-100, 100, 0.1f), i.def * k, pct); break;
                case 's': add (id, n, logR (i.lo, i.hi, 0.01f), i.def, [] (float v) { return comma (v, 2) + " s"; }); break;
                case 'h': add (id, n, logR (i.lo, i.hi, 1), i.def, hzT, hzF); break;
                case 'd': add (id, n, lin (i.lo, i.hi, 0.1f), i.def, db); break;
                case 'q': add (id, n, logR (i.lo, i.hi, 0.001f), i.def, k2); break;
                case 'f': l.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), n, StringArray { "Linear 1", "Linear 2", "Exp. 1", "Exp. 2" }, (int) i.def)); break;
                case 'b': l.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), n, i.def > 0.5f)); break;
                default:  if (f == hole::sRelease) add (id, n, lin (5, 100, 5), i.def, [] (float v) { return String (roundToInt (v)); });
                          else if (f == hole::sHigh) add (id, n, lin (i.lo, i.hi, 0.001f), i.def, k3); else add (id, n, lin (i.lo, i.hi, 0.1f), i.def, k2);
            }
        }
    }
    // Extras propios (Color): a 0 o apagados, el hardware tal cual
    add ("color", "Color", lin (0, 100, 0.1f), 0, pct);
    add ("move", "Movimiento", lin (0, 100, 0.1f), 0, pct);
    add ("fb", "Feedback", lin (0, 100, 0.1f), 0, pct);
    add ("shim", "Shimmer", lin (0, 100, 0.1f), 0, pct);
    add ("shimst", "Shimmer Tono", lin (-24, 24, 1), 12, [] (float v) { const int n = roundToInt (v); return (n > 0 ? "+" : "") + String (n) + " st"; });
    add ("fblow", "Feedback Graves", logR (20, 1000, 1), 150, hzT, hzF);
    add ("fbhigh", "Feedback Brillo", logR (1000, 18000, 1), 7000, hzT, hzF);
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("infinite", 1), "Infinite", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("freeze", 1), "Freeze", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("mutee", 1), "Mute Reflexiones", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID ("mutet", 1), "Mute Cola", false));
    for (int k = 0; k < 2; ++k) add (k ? "volt" : "vole", k ? "Volumen Cola" : "Volumen Reflexiones", NormalisableRange<float> (-60, 12, 0.1f, 2.6f), 0, [db] (float v) { return v <= -59.95f ? String ("-inf") : db (v); }, [] (const String& t) { return t.containsIgnoreCase ("inf") ? -60.0f : (float) parse (t); });
    for (int k = 0; k < 2; ++k)
    {
        const String i = k ? "pre" : "eq", n = k ? "Pre EQ" : "EQ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID (i, 1), n, false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID (i + "link", 1), n + " L = R", true));
        if (k == 0) l.add (std::make_unique<AudioParameterBool> (ParameterID ("eqms", 1), "EQ en Medio y Lados", false));      // propio: el de despues, en M/S
        for (int s = 0; s < 2; ++s)
        {
            const String r = s ? "r" : "", t = s ? " R" : "";
            add (i + "bh" + r, n + " Bass Freq" + t, logR (16, 6300, 1), 500, hzT, hzF); add (i + "bd" + r, n + " Bass Level" + t, lin (-12, 12, 0.1f), 0, db);
            add (i + "mh" + r, n + " Mid Freq" + t, logR (63, 18000, 1), 1000, hzT, hzF); add (i + "md" + r, n + " Mid Level" + t, lin (-12, 12, 0.1f), 0, db); add (i + "mq" + r, n + " Mid Q" + t, logR (0.267f, 34.62f, 0.001f), 1.414f, k2);
            add (i + "th" + r, n + " Treble Freq" + t, logR (400, 18000, 1), 4000, hzT, hzF); add (i + "td" + r, n + " Treble Level" + t, lin (-12, 12, 0.1f), 0, db);
        }
    }
    for (int s = 0; s < 2; ++s) add (s ? "lvr" : "lvl", String ("Output Level ") + (s ? "R" : "L"), lin (-100, 100, 0.1f), 100, pct);
    for (int q = 0; q < 2; ++q)
    {
        const String pre = q ? "Post " : "Pre ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID (q ? "xbtype" : "xatype", 1), pre + "Effect", fxNames(), 0));
        for (int f = 0; f < hole::numFxFields; ++f)
        {
            const auto& i = hole::fxInfo (f); const String id = fxId (q, f), n = pre + String (i.name).trim();
            switch (i.unit)
            {
                case '%': add (id, n, lin (i.lo * 100, i.hi * 100, 0.1f), i.def * 100, pct); break;
                case 'r': add (id, n, logR (i.lo, i.hi, 0.01f), i.def, [] (float v) { return comma (v, v < 1 ? 2 : 1) + " Hz"; }); break;
                case 'h': add (id, n, logR (i.lo, i.hi, 1), i.def, hzT, hzF); break;
                case 'd': add (id, n, lin (i.lo, i.hi, 0.1f), i.def, db); break;
                case 'q': add (id, n, logR (i.lo, i.hi, 0.001f), i.def, k2); break;
                case 'm': add (id, n, NormalisableRange<float> (i.lo, i.hi, 1, 0.35f), i.def, [] (float v) { return String (roundToInt (v)) + " ms"; }); break;
                case 'p': add (id, n, lin (i.lo, i.hi, 1), i.def, [] (float v) { return comma (v * 0.025, 3) + " ms"; }, [] (const String& t) { return (float) (parse (t) * 40); }); break;
                case 'g': l.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), n, fxTriggers(), (int) i.def)); break;
                case 'a': l.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), n, panTriggers(), (int) i.def)); break;
                case 'e': add (id, n, lin (i.lo, i.hi, 1), i.def, [] (float v) { return String (roundToInt (v)) + u8 ("°"); }); break;
                case 'o': l.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), n, HoleProcessor::fxWaves(), (int) i.def)); break;
                default:  l.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), n + " Inverse", i.def > 0.5f));
            }
        }
    }
    return l;
}

HoleProcessor::HoleProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo()).withOutput ("Output", AudioChannelSet::stereo())),
      apvts (*this, nullptr, "THEHOLE", layout())
{
    // listas de ecos de partida, propias
    Random rnd (11);
    for (int q = 0; q < 3; ++q) for (int s = 0; s < 2; ++s)
    {
        float t = 1;
        for (int k = 0; k < hole::kEarly; ++k)
        {
            const bool used = k < (q == 0 ? 24 : 12); ecos[q][k][s][0] = std::round (t); ecos[q][k][s][1] = used ? std::round (1000.0f * std::pow (0.84f, (float) k) * (k % 3 == 2 ? -1.0f : 1.0f)) / 1000.0f : 0.0f;
            t += 180.0f + rnd.nextFloat() * 520.0f;
        }
    }
    for (auto& h : hole::factoryHalls()) factory.push_back ({ h.name, h.p });
    for (auto& h : hole::holePresets()) own.push_back ({ u8 (h.name), h.p, true, false, h.family });
    presetName = factory[1].name;
    for (auto* q : getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (q)) presetIds.add (w->paramID);
    clean = snapshot();
    auto g = [this] (const String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); all[numAll++] = p; return p; };
    revL = g ("revl"); revR = g ("revr"); time = g ("time"); scale = g ("scale"); presence = g ("presence"); high = g ("high"); bassHz = g ("basshz"); bassDb = g ("bassdb");
    spread = g ("spread"); size = g ("size"); algo = g ("algo");
    for (size_t k = 0; k < 2; ++k)
    {
        const String i = k ? "pre" : "eq"; eqOnV[k] = g (i); eqLink[k] = g (i + "link");
        for (size_t f = 0; f < 14; ++f) eqV[k][f] = g (i + eqFields[f % 7] + (f < 7 ? "" : "r"));
        outV[k] = g (k ? "lvr" : "lvl"); fxType[k] = g (k ? "xbtype" : "xatype"); for (int f = 0; f < hole::numFxFields; ++f) fxV[k][(size_t) f] = g (fxId ((int) k, f));
    }
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) for (int k = 0; k < 2; ++k) taps[(size_t) (t * 4 + s * 2 + k)] = g (tapId (t, s, k == 1));
    for (int v = 0; v < 3; ++v) for (int k = 0; k < 4; ++k) gateV[(size_t) (v * 4 + k)] = g (gateId (v, "tfde"[k]));
    gOutL = g ("gol"); gOutR = g ("gor"); gRel = g ("grel"); muteE = g ("mutee"); muteT = g ("mutet"); volE = g ("vole"); volT = g ("volt");
    for (int s = 0; s < 2; ++s) { const String e = s ? "r" : "l"; const auto k = (size_t) s; panV[k] = g ("pan" + e); dirV[k] = g ("dir" + e); sndV[k] = g ("snd" + e); out1V[k] = g ("out" + e); }
    erSend = g ("ersend"); sWhisP = g ("swhis"); eqMsP = g ("eqms"); widthP = g ("width"); turboP = g ("turbo"); turboTP = g ("turbot"); turboFbP = g ("turbofb"); turboAmtP = g ("turboamt"); sDriveP = g ("sdrive"); sTimeP = g ("stime"); sToneP = g ("stone"); colorP = g ("color"); moveP = g ("move"); shimP = g ("shim"); shimStP = g ("shimst"); fbP = g ("fb"); fbLowP = g ("fblow"); fbHighP = g ("fbhigh"); infP = g ("infinite"); frzP = g ("freeze");
    for (int q = 0; q < 2; ++q) { slotType[(size_t) q] = g ("s" + String (q + 1) + "type"); for (int f = 0; f < hole::numSlotFields; ++f) slotV[(size_t) q][(size_t) f] = g (slotId (q, f)); }
    jassert (numAll <= all.size());
    mix = apvts.getRawParameterValue ("mix"); gain = apvts.getRawParameterValue ("gain"); inGain = apvts.getRawParameterValue ("ingain"); delayP = apvts.getRawParameterValue ("delay");
    invP = apvts.getRawParameterValue ("inv"); invBlurP = apvts.getRawParameterValue ("invblur"); invTimeP = apvts.getRawParameterValue ("invtime"); invNormP = apvts.getRawParameterValue ("invnorm");
    builder.startThread (juce::Thread::Priority::low); startTimerHz (20);
}

HoleProcessor::~HoleProcessor() { stopTimer(); builder.stopThread (3000); }

// ───────── Inversa ─────────
uint64_t HoleProcessor::fingerprint() const
{
    uint64_t h = 1469598103934665603ull;
    auto mixIn = [&h] (uint32_t v) { h = (h ^ v) * 1099511628211ull; };
    for (size_t i = 0; i < numAll; ++i) { float v = all[i]->load(); uint32_t u; std::memcpy (&u, &v, 4); mixIn (u); }
    mixIn ((uint32_t) ecoVersion.load()); mixIn (invBlurP->load() > 0.5f ? 7u : 3u);
    return h;
}

bool HoleProcessor::Builder::buildNow()
{
    const ScopedLock sl (lock);
    if (p.invP->load() < 0.5f) { p.reverb.rev.drop(); built = 0; builtSec = -1; return false; }
    const uint64_t f = p.fingerprint(); const float sec = p.invTimeP->load();
    if (f == built && sec == builtSec) return false;
    p.reverb.rev.offer (hole::buildReverse (p.current(), sec, p.invBlurP->load() > 0.5f)); built = f; builtSec = sec; return true;
}

void HoleProcessor::Builder::run()
{
    while (! threadShouldExit())
    {
        wait (30);
        { const ScopedLock sl (lock); p.reverb.rev.collect(); }
        if (p.invP->load() < 0.5f) { const ScopedLock sl (lock); p.reverb.rev.drop(); built = 0; builtSec = -1; continue; }
        const uint64_t f = p.fingerprint(); const float sec = p.invTimeP->load(); const int64_t now = Time::currentTimeMillis();
        if (f != seen || sec != seenSec) { seen = f; seenSec = sec; since = now; }
        // al encenderla, enseguida; despues, cuando los mandos se quedan quietos 120 ms
        if ((f != built || sec != builtSec) && (builtSec < 0 || now - since >= 120)) buildNow();
    }
}

// Al DAW se le dice el retraso que tocara, aunque no este sonando; si el mando se mueve, cuando se queda quieto 150 ms
void HoleProcessor::timerCallback()
{
    const int want = *invP > 0.5f ? hole::Reverb::latencyFor (invTimeP->load(), jmax (8000.0, getSampleRate())) : 0;
    if (want != wantLatency) { wantLatency = want; wantTicks = 0; return; }
    if (want != getLatencySamples() && ++wantTicks >= 3) setLatencySamples (want);
}

hole::HallParams HoleProcessor::current() const
{
    hole::HallParams p;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s)
        p.tap[t][s] = { roundToInt (taps[(size_t) (t * 4 + s * 2)]->load() * 40.0f), taps[(size_t) (t * 4 + s * 2 + 1)]->load() * 0.01f };
    p.reverbLevel[0] = *revL * 0.01f; p.reverbLevel[1] = *revR * 0.01f;
    p.time = *time; p.timeScale = *scale * 0.01f; p.presence = *presence; p.rotateHigh = *high; p.rotateBassHz = *bassHz; p.rotateBassDb = *bassDb; p.spread = *spread; p.size = *size;
    for (size_t k = 0; k < 2; ++k)
    {
        for (size_t s = 0; s < 2; ++s)
        {
            const auto* e = eqV[k].data() + (s == 1 && *eqLink[k] < 0.5f ? 7 : 0);
            (k ? p.preEq : p.eq)[s] = hole::EqParams { eqOnV[k]->load() > 0.5f, e[0]->load(), e[1]->load(), e[2]->load(), e[3]->load(), e[4]->load(), e[5]->load(), e[6]->load() };
        }
        p.output[k] = *outV[k] * 0.01f; p.fx[k].type = roundToInt (fxType[k]->load());
        for (int f = 0; f < hole::numFxFields; ++f) p.fx[k].v[f] = fxV[k][(size_t) f]->load() / fxScale (f);
    }
    p.algorithm = roundToInt (algo->load());
    p.spread = jmin (hole::maxSpread (p.algorithm), p.spread); p.size = jmin (hole::maxSize (p.algorithm), p.size);
    for (size_t v = 0; v < 3; ++v) p.gate.voice[v] = { roundToInt (gateV[v * 4]->load() * 40.0f), roundToInt (gateV[v * 4 + 1]->load()), gateV[v * 4 + 2]->load() > 0.5f, gateV[v * 4 + 3]->load() };
    p.gate.center[0] = *gOutL * 0.01f; p.gate.center[1] = *gOutR * 0.01f; p.gate.release = *gRel;
    for (size_t s = 0; s < 2; ++s)
    {
        p.pan[s] = *panV[s] * 0.01f; p.direct[s] = *dirV[s] * 0.01f; p.dual.send[s] = *sndV[s] * 0.01f; p.dual.out1[s] = *out1V[s] * 0.01f;
        auto& q = p.dual.slot[s]; q.type = roundToInt (slotType[s]->load());
        for (int f = 0; f < hole::numSlotFields; ++f) q.v[f] = slotV[s][(size_t) f]->load() / slotScale (f);
        for (int k = 0; k < hole::kMonoEarly; ++k) for (int e = 0; e < 2; ++e) q.early[k][e] = { (int) eco ((int) s + 1, k, e, false), eco ((int) s + 1, k, e, true) };
        for (int k = 0; k < hole::kEarly; ++k) p.early[k][s] = { (int) eco (0, k, (int) s, false), eco (0, k, (int) s, true) };
    }
    p.earlySend = *erSend * 0.01f; p.delayMs = delayP->load();
    p.color = *colorP * 0.01f; p.move = *moveP * 0.01f; p.shimmer = *shimP * 0.01f; p.shimmerSemis = *shimStP; p.feedback = *fbP * 0.01f; p.fbLowHz = *fbLowP; p.fbHighHz = *fbHighP; p.infinite = *infP > 0.5f; p.freeze = *frzP > 0.5f;
    p.eqMs = *eqMsP > 0.5f; p.width = *widthP * 0.01f;
    p.turbo = *turboP > 0.5f; p.turboMs = *turboTP; p.turboFb = *turboFbP * 0.01f; p.turboAmt = *turboAmtP * 0.01f;
    p.spring = { sDriveP->load(), sTimeP->load() / 2.7f, sToneP->load() * 0.01f, sWhisP->load() > 0.5f };
    if (p.algorithm >= hole::algEarly) p.presence = 1;       // en el hardware estos tipos no lo llevan
    p.muteEarly = *muteE > 0.5f; p.muteTail = *muteT > 0.5f;
    p.volume[0] = Decibels::decibelsToGain (volE->load(), -59.95f); p.volume[1] = Decibels::decibelsToGain (volT->load(), -59.95f);
    return p;
}

void HoleProcessor::prepareToPlay (double fs, int block)
{
    reverb.prepare (fs); reverb.hall.setNow (current()); reverb.setDelayNow (delayP->load() * 0.001);
    // Inversa: lista ya desde el principio (al exportar no hay tiempo de esperar al otro hilo)
    builder.buildNow(); reverb.setInverse (*invP > 0.5f, Decibels::decibelsToGain (invNormP->load(), -59.95f)); reverb.startNow(); setLatencySamples (reverb.latencySamples()); wantLatency = reverb.latencySamples();
    for (size_t i = 0; i < numAll; ++i) last[i] = all[i]->load();
    tmp.setSize (6, jmax (block, 64));
    wetS.reset (fs, 0.02); dryS.reset (fs, 0.02); inS.reset (fs, 0.02); inS.setCurrentAndTargetValue (Decibels::decibelsToGain (inGain->load()));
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
    if (const int e = ecoVersion.load(); e != lastEco) { lastEco = e; changed = true; }
    if (changed) reverb.hall.set (current());
    reverb.setDelay (delayP->load() * 0.001);
    reverb.setInverse (*invP > 0.5f, Decibels::decibelsToGain (invNormP->load(), -59.95f));
    const float m = *mix * 0.01f;
    wetS.setTargetValue (m * Decibels::decibelsToGain (gain->load())); dryS.setTargetValue (1 - m); inS.setTargetValue (Decibels::decibelsToGain (inGain->load()));

    const int n = b.getNumSamples(), cap = tmp.getNumSamples();
    const bool mono = getMainBusNumInputChannels() < 2;
    if (mono) b.copyFrom (1, 0, b, 0, 0, n);
    for (int pos = 0; pos < n; pos += cap)
    {
        const int k = jmin (cap, n - pos);
        // Entrada: solo lo que va a la reverb; el original no cambia
        for (int i = 0; i < k; ++i) { const float g = inS.getNextValue(); for (int c = 0; c < 2; ++c) { const float x = b.getSample (c, pos + i); tmp.setSample (c, i, g * x); tmp.setSample (c + 4, i, x); } }
        // el original va en 4 y 5: con la Inversa encendida sale retrasado igual que la reverb
        reverb.process (tmp.getReadPointer (0), tmp.getReadPointer (1), tmp.getWritePointer (2), tmp.getWritePointer (3), k, tmp.getWritePointer (4), tmp.getWritePointer (5));
        for (int i = 0; i < k; ++i)
        {
            const float w = wetS.getNextValue(), d = dryS.getNextValue();
            for (int c = 0; c < 2; ++c) b.setSample (c, pos + i, d * tmp.getSample (c + 4, i) + w * tmp.getSample (c + 2, i));
        }
    }
    for (int c = 0; c < 2; ++c) meter[c].store (jmax (meter[c].load() * 0.9f, b.getMagnitude (c, 0, n)));
}

double HoleProcessor::getTailLengthSeconds() const { const double inv = *invP > 0.5f ? (double) reverb.latencySamples() / jmax (1.0, getSampleRate()) : 0.0, tur = *turboP > 0.5f ? jmin (60.0, hole::Turbo::seconds (*turboTP, *turboFbP * 0.01f)) : 0.0; return inv + tur + tailOnly(); }
double HoleProcessor::tailOnly() const { if (*infP > 0.5f || *frzP > 0.5f) return std::numeric_limits<double>::infinity(); if (*fbP > 0 || *shimP > 0) return 99.0; const int a = roundToInt (algo->load()); if (a == hole::algGate || a == hole::algEarly) return 3.0; if (a == hole::algDual) return 20.0; if (a == hole::algSpring) return (double) sTimeP->load() * 1.6 + 1.0; return jmin (99.0, (double) time->load() * 1.3 + 1.0); }

void HoleProcessor::setParam (const String& id, float v)
{
    if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
}

void HoleProcessor::setEco (int set, int k, int side, bool level, float v)
{
    ecos[set][k][side][level ? 1 : 0] = level ? jlimit (-1.0f, 1.0f, v) : jlimit (1.0f, 32767.0f, std::round (v)); ++ecoVersion;
}

void HoleProcessor::applyPreset (const Preset& q)
{
    if (! q.usable) return;
    const auto& p = q.p;
    for (int t = 0; t < hole::numTaps; ++t) for (int s = 0; s < 2; ++s) { setParam (tapId (t, s, false), (float) p.tap[t][s].words * 0.025f); setParam (tapId (t, s, true), p.tap[t][s].level * 100); }
    setParam ("revl", p.reverbLevel[0] * 100); setParam ("revr", p.reverbLevel[1] * 100); setParam ("time", p.time); setParam ("scale", p.timeScale * 100);
    setParam ("presence", p.presence); setParam ("high", p.rotateHigh); setParam ("basshz", p.rotateBassHz); setParam ("bassdb", p.rotateBassDb); setParam ("spread", p.spread); setParam ("size", p.size);
    setParam ("algo", (float) p.algorithm); setParam ("delay", p.delayMs);
    setParam ("color", p.color * 100); setParam ("move", p.move * 100); setParam ("shim", p.shimmer * 100); setParam ("shimst", p.shimmerSemis); setParam ("fb", p.feedback * 100); setParam ("fblow", p.fbLowHz); setParam ("fbhigh", p.fbHighHz); setParam ("infinite", p.infinite ? 1.0f : 0.0f); setParam ("freeze", p.freeze ? 1.0f : 0.0f);
    setParam ("sdrive", p.spring.drive); setParam ("stime", p.spring.time * 2.7f); setParam ("stone", p.spring.tone * 100); setParam ("swhis", p.spring.whistle ? 1.0f : 0.0f);
    setParam ("eqms", p.eqMs ? 1.0f : 0.0f); setParam ("width", p.width * 100);
    setParam ("turbo", p.turbo ? 1.0f : 0.0f); setParam ("turbot", p.turboMs); setParam ("turbofb", p.turboFb * 100); setParam ("turboamt", p.turboAmt * 100);
    // la Inversa no es del preset: se queda como este, para poder pasar presets con ella encendida
    // Los presets de dentro del plugin y los del hardware: sin mutes, volumenes a 0 dB y Mezcla, Entrada y Salida de partida, salvo las que tengan el candado cerrado
    const float start[3] { 100, 0, 0 }; for (int k = 0; k < 3; ++k) if (! locked (k)) setParam (lockId (k), start[k]);
    setParam ("mutee", 0); setParam ("mutet", 0);
    for (int k = 0; k < 2; ++k) setParam (k ? "volt" : "vole", p.volume[k] >= 0.999f && p.volume[k] <= 1.001f ? 0.0f : jmax (-60.0f, Decibels::gainToDecibels (p.volume[k])));      // los de Tadeo pueden traer otro
    if (p.algorithm == hole::algGate)
    {
        for (int v = 0; v < 3; ++v)
        {
            const auto& q2 = p.gate.voice[v];
            setParam (gateId (v, 't'), (float) q2.words * 0.025f); setParam (gateId (v, 'f'), (float) q2.form); setParam (gateId (v, 'd'), q2.reverse ? 1.0f : 0.0f); setParam (gateId (v, 'e'), q2.seconds);
        }
        setParam ("gol", p.gate.center[0] * 100); setParam ("gor", p.gate.center[1] * 100); setParam ("grel", p.gate.release);
    }
    for (int s = 0; s < 2; ++s) { const String e = s ? "r" : "l"; setParam ("pan" + e, p.pan[s] * 100); setParam ("dir" + e, p.direct[s] * 100); }
    if (p.algorithm == hole::algEarly)
    {
        setParam ("ersend", p.earlySend * 100);
        for (int k = 0; k < hole::kEarly; ++k) for (int s = 0; s < 2; ++s) { setEco (0, k, s, false, (float) p.early[k][s].words); setEco (0, k, s, true, p.early[k][s].level); }
    }
    if (p.algorithm == hole::algDual)
        for (int i = 0; i < 2; ++i)
        {
            const String e = i ? "r" : "l"; setParam ("snd" + e, p.dual.send[i] * 100); setParam ("out" + e, p.dual.out1[i] * 100);
            const auto& d = p.dual.slot[i]; setParam ("s" + String (i + 1) + "type", (float) d.type);
            for (int f = 0; f < hole::numSlotFields; ++f) setParam (slotId (i, f), d.v[f] * slotScale (f));
            if (d.type == hole::monoEarly) for (int k = 0; k < hole::kMonoEarly; ++k) for (int s = 0; s < 2; ++s) { setEco (i + 1, k, s, false, (float) d.early[k][s].words); setEco (i + 1, k, s, true, d.early[k][s].level); }
        }
    // los mutes y sus volumenes no son del preset: se quedan como esten
    for (int k = 0; k < 2; ++k)
    {
        const String i = k ? "pre" : "eq"; const auto* e = k ? p.preEq : p.eq; bool same = true;
        for (size_t f = 0; f < 7; ++f) { float v[2]; for (int s = 0; s < 2; ++s) { const float all7[7] { e[s].bassHz, e[s].bassDb, e[s].midHz, e[s].midDb, e[s].midQ, e[s].trebleHz, e[s].trebleDb }; v[s] = all7[f]; setParam (i + eqFields[f] + (s ? "r" : ""), v[s]); } same = same && v[0] == v[1]; }
        setParam (i, e[0].on ? 1.0f : 0.0f); setParam (i + "link", same ? 1.0f : 0.0f);
        setParam (k ? "lvr" : "lvl", p.output[k] * 100);
        // el tipo, con todos sus valores: los de los otros tipos no se tocan
        const auto& x = p.fx[k]; setParam (k ? "xbtype" : "xatype", (float) x.type);
        for (int f : hole::fxFields (x.type)) setParam (fxId (k, f), x.v[f] * fxScale (f));
    }
    presetName = q.name; presetIsUser = false; clean = snapshot();
}

std::vector<float> HoleProcessor::snapshot() const
{
    std::vector<float> v; v.reserve ((size_t) presetIds.size() + 800);
    for (auto& id : presetIds) v.push_back ((id == "mix" && locked (lockMix)) || (id == "ingain" && locked (lockIn)) || (id == "gain" && locked (lockOut)) ? 0.0f : raw (id));      // con candado no cuenta como cambio
    for (int q = 0; q < 3; ++q) for (int k = 0; k < ecoCount (q); ++k) for (int s = 0; s < 2; ++s) { v.push_back (eco (q, k, s, false)); v.push_back (std::round (eco (q, k, s, true) * 1024)); }
    return v;
}

String HoleProcessor::ecosText (int q) const
{
    StringArray v; for (int k = 0; k < ecoCount (q); ++k) for (int e = 0; e < 2; ++e) { v.add (String ((int) eco (q, k, e, false))); v.add (String (roundToInt (eco (q, k, e, true) * 1024))); }
    return v.joinIntoString (" ");
}
void HoleProcessor::ecosFromText (int q, const String& t)
{
    const auto v = StringArray::fromTokens (t, " ", ""); if (v.size() != ecoCount (q) * 4) return;
    for (int k = 0; k < ecoCount (q); ++k) for (int e = 0; e < 2; ++e) { setEco (q, k, e, false, (float) v[k * 4 + e * 2].getIntValue()); setEco (q, k, e, true, (float) v[k * 4 + e * 2 + 1].getIntValue() / 1024.0f); }
}

// ───────── presets del usuario ─────────
StringArray HoleProcessor::userPresets()
{
    StringArray n; for (auto& f : userFolder().findChildFiles (File::findFiles, false, "*.thehole")) n.add (f.getFileNameWithoutExtension());
    n.sortNatural(); return n;
}
bool HoleProcessor::saveUser (const String& t)
{
    const auto name = cleanPresetName (t); if (name.isEmpty() || ! userFolder().createDirectory()) return false;
    XmlElement x ("PRESETTHEHOLE"); x.setAttribute ("version", TH_VERSION);
    for (auto& id : presetIds) { auto* p = x.createNewChildElement ("P"); p->setAttribute ("id", id); p->setAttribute ("v", (double) raw (id)); }
    for (int q = 0; q < 3; ++q) x.setAttribute ("ecos" + String (q), ecosText (q));
    for (auto& old : userPresets()) if (old != name && old.equalsIgnoreCase (name)) userFile (old).deleteFile();      // el mismo nombre con otras mayusculas es el mismo preset
    if (! x.writeTo (userFile (name))) return false;
    presetName = name; presetIsUser = true; clean = snapshot(); return true;
}
bool HoleProcessor::loadUser (const String& name)
{
    const auto x = parseXML (userFile (name)); if (x == nullptr || ! x->hasTagName ("PRESETTHEHOLE")) return false;
    std::map<String, float> v; for (auto* p : x->getChildWithTagNameIterator ("P")) v[p->getStringAttribute ("id")] = (float) p->getDoubleAttribute ("v");
    if (v.size() < 20) return false;      // incompleto: mejor no tocar nada
    for (auto& id : presetIds)      // lo que un preset antiguo no traiga, a su valor de partida
    {
        if ((id == "mix" && locked (lockMix)) || (id == "ingain" && locked (lockIn)) || (id == "gain" && locked (lockOut))) continue;
        auto* p = apvts.getParameter (id); const auto i = v.find (id);
        const float to = i != v.end() && std::isfinite (i->second) ? p->convertTo0to1 (i->second) : p->getDefaultValue();
        if (p->getValue() != to) { p->beginChangeGesture(); p->setValueNotifyingHost (to); p->endChangeGesture(); }
    }
    for (int q = 0; q < 3; ++q) ecosFromText (q, x->getStringAttribute ("ecos" + String (q)));
    presetName = name; presetIsUser = true; clean = snapshot(); return true;
}
bool HoleProcessor::renameUser (const String& from, const String& t)
{
    const auto to = cleanPresetName (t); if (to.isEmpty()) return false;
    if (to == from) return true;
    if (! userFile (from).existsAsFile() || (userPresets().contains (to, true) && ! to.equalsIgnoreCase (from)) || ! userFile (from).moveFileTo (userFile (to))) return false;
    if (presetIsUser && presetName == from) presetName = to;
    return true;
}
bool HoleProcessor::deleteUser (const String& name)
{
    const auto f = userFile (name); if (! f.existsAsFile()) return false;
    const bool ok = f.moveToTrash() || f.deleteFile(); if (ok && presetIsUser && presetName == name) presetIsUser = false;
    return ok;
}

bool HoleProcessor::loadSysex (const File& f, String& message)
{
    MemoryBlock m;
    if (f.getSize() > 8 * 1024 * 1024 || ! f.loadFileAsData (m)) { message = "No se puede leer el archivo."; return false; }
    const auto r = sysex::read (static_cast<const uint8_t*> (m.getData()), m.getSize());
    if (r.empty()) { message = u8 ("No hay presets del hardware en ese archivo."); return false; }
    std::vector<Preset> v; int halls = 0;
    for (auto& q : r) { v.push_back ({ String (q.name), q.p, q.ready, q.otherEffects }); halls += q.ready ? 1 : 0; }
    imported = std::move (v); importedFrom = f.getFileNameWithoutExtension();
    message = String (r.size()) + " presets, " + String (halls) + u8 (" se pueden usar.");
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
    s.setProperty ("presetuser", presetIsUser, nullptr); s.setProperty ("presetedited", edited(), nullptr);
    for (int q = 0; q < 3; ++q) s.setProperty ("ecos" + String (q), ecosText (q), nullptr);
    if (auto x = s.createXml()) copyXmlToBinary (*x, d);
}

void HoleProcessor::setStateInformation (const void* d, int n)
{
    if (auto x = getXmlFromBinary (d, n)) if (x->hasTagName (apvts.state.getType()))
    {
        auto t = ValueTree::fromXml (*x); presetName = t.getProperty ("preset", "").toString(); apvts.replaceState (t);
        for (int q = 0; q < 3; ++q) ecosFromText (q, t.getProperty ("ecos" + String (q), "").toString());
        presetIsUser = (bool) t.getProperty ("presetuser", false); clean = snapshot();
        if ((bool) t.getProperty ("presetedited", false)) clean.clear();
    }
}

AudioProcessorEditor* HoleProcessor::createEditor() { return new HoleEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HoleProcessor(); }
