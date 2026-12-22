#pragma once
#include "SysEx.h"
#include "dsp/Presets.h"
#include "dsp/Reverb.h"
#include <juce_audio_utils/juce_audio_utils.h>

class HoleProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    HoleProcessor();
    ~HoleProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "The Hole"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    double tailOnly() const;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Presets: los de fabrica y los que vengan de un SysEx del hardware
    struct Preset { juce::String name; hole::HallParams p; bool usable = true, otherEffects = false; juce::String family; };
    std::vector<Preset> own, factory, imported;          // los de The Hole, los tres halls medidos y los del SysEx
    juce::String importedFrom, presetName;
    bool loadSysex (const juce::File&, juce::String& message);
    // El ultimo SysEx abierto se copia aqui y vuelve a estar en la lista la proxima vez
    static juce::File sysexFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("The Hole/SysEx"); }
    void restoreSysex();
    void applyPreset (const Preset&);

    // Presets del usuario: un archivo por preset, con todos los mandos. Mezcla, Entrada y Salida tienen candado: cerrado, no cambian con el preset
    enum Lock { lockMix, lockIn, lockOut };
    static const char* lockId (int k) { static const char* const t[3] { "mix", "ingain", "gain" }; return t[k]; }
    bool locked (int k) const { return (bool) apvts.state.getProperty (juce::String ("lock") + lockId (k), false); }
    void setLocked (int k, bool on) { apvts.state.setProperty (juce::String ("lock") + lockId (k), on, nullptr); }
    static juce::File& userFolder() { static juce::File f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("The Hole/Presets"); return f; }
    static juce::File userFile (const juce::String& name) { return userFolder().getChildFile (name + ".thehole"); }
    static juce::String cleanPresetName (const juce::String& t) { return juce::File::createLegalFileName (t.trim()).trim().trimCharactersAtStart (".").substring (0, 60).trim(); }
    static juce::StringArray userPresets();
    bool saveUser (const juce::String& name);
    bool loadUser (const juce::String& name);
    bool renameUser (const juce::String& from, const juce::String& to);
    bool deleteUser (const juce::String& name);          // a la papelera
    bool presetIsUser = false;
    bool edited() const { return clean != snapshot(); }  // se ha movido algo desde que se eligio
    hole::HallParams current() const;

    static juce::String tapId (int tap, int side, bool level) { return "t" + juce::String (tap) + (side ? "r" : "l") + (level ? "n" : "t"); }
    static juce::String gateId (int voice, char what) { return juce::String ("g") + juce::String::charToString (what) + "lrc"[voice]; }   // what: t tiempo, f forma, d direccion, e envolvente
    static juce::String slotId (int slot, int field) { return "s" + juce::String (slot + 1) + hole::fieldInfo (field).id; }
    static float slotScale (int field) { const char u = hole::fieldInfo (field).unit; return u == 't' ? 0.025f : u == '%' ? 100.0f : 1.0f; }     // del motor al mando

    static juce::String fxId (int slot, int field) { return juce::String (slot ? "xb" : "xa") + hole::fxInfo (field).id; }        // 0 antes, 1 despues
    static float fxScale (int field) { return hole::fxInfo (field).unit == '%' ? 100.0f : 1.0f; }
    static juce::StringArray panTriggers() { return { "Sin disparo", "Entrada L", "Entrada R", "Salida L", "Salida R" }; }
    static juce::StringArray fxWaves() { return { "Seno", juce::String::fromUTF8 ("Tri\xc3\xa1ngulo"), "Especial 1", "Especial 2", "Cuadrada" }; }
    static juce::StringArray fxNames() { return { "Sin efecto", "Phaser", "Flanger", "Exciter", "Exciter mono", "Gate", "Autopan" }; }

    static juce::StringArray fxTriggers() { return { "Entrada L", "Entrada R", "Entrada L+R", "Salida L", "Salida R", "Salida L+R" }; }

    // Listas de ecos: 0 Early Reflection (48), 1 y 2 las de los dobles (23). Se guardan con el proyecto; no son parametros del DAW
    static int ecoCount (int set) { return set == 0 ? hole::kEarly : hole::kMonoEarly; }
    float eco (int set, int k, int side, bool level) const { return ecos[(size_t) set][(size_t) k][(size_t) side][level ? 1 : 0].load(); }
    void setEco (int set, int k, int side, bool level, float v);
    std::atomic<int> ecoVersion { 0 };

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meter[2] { 0, 0 };
    const hole::Fx& effect (int slot) const { return reverb.hall.effect (slot); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    // Inversa: la reverb dada la vuelta se calcula en este hilo cada vez que cambia algo (y se queda quieto 120 ms)
    struct Builder : juce::Thread
    {
        explicit Builder (HoleProcessor& q) : juce::Thread ("The Hole: Inversa"), p (q) {}
        void run() override;
        bool buildNow();                                 // calcula ya, si hace falta (al preparar)
        HoleProcessor& p; uint64_t seen = 0, built = 0; float seenSec = 0, builtSec = -1; int64_t since = 0;
        juce::CriticalSection lock;
    };
    uint64_t fingerprint() const;                        // cambia si cambia cualquier ajuste de la reverb
    void timerCallback() override;                       // avisa al DAW del retraso
    int wantLatency = 0, wantTicks = 0;
    void setParam (const juce::String& id, float v);
    std::vector<float> snapshot() const; std::vector<float> clean;
    juce::StringArray presetIds;                         // los parametros que guarda un preset
    juce::String ecosText (int set) const; void ecosFromText (int set, const juce::String&);
    float raw (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    hole::Reverb reverb;
    Builder builder { *this };
    std::array<std::atomic<float>*, 480> all {};
    std::array<float, 480> last {};
    std::atomic<float> ecos[3][hole::kEarly][2][2];
    int lastEco = -1;
    std::array<std::array<std::atomic<float>*, hole::numSlotFields>, 2> slotV {};
    std::array<std::atomic<float>*, 2> slotType {}, panV {}, dirV {}, sndV {}, out1V {}, outV {}, fxType {}, eqOnV {}, eqLink {};
    std::array<std::array<std::atomic<float>*, hole::numFxFields>, 2> fxV {};
    std::array<std::array<std::atomic<float>*, 14>, 2> eqV {};          // despues y antes: siete mandos de L (o de los dos) y siete de R
    std::atomic<float>* eqMsP, *widthP, *turboP, *turboTP, *turboFbP, *turboAmtP, *invP, *invBlurP, *invTimeP, *invNormP, *sWhisP, *erSend, *sDriveP, *sTimeP, *sToneP, *colorP, *moveP, *shimP, *shimStP, *fbP, *fbLowP, *fbHighP, *infP, *frzP;
    std::array<std::atomic<float>*, hole::numTaps * 4> taps {};
    std::array<std::atomic<float>*, 12> gateV {};       // por voz (L, R, centro): tiempo, forma, direccion, envolvente
    std::atomic<float>*gOutL, *gOutR, *gRel, *muteE, *muteT, *volE, *volT;
    std::atomic<float>*revL, *revR, *time, *scale, *presence, *high, *bassHz, *bassDb, *spread, *size, *algo, *mix, *gain, *inGain, *delayP;
    juce::SmoothedValue<float> wetS, dryS, inS;
    juce::AudioBuffer<float> tmp;
    size_t numAll = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoleProcessor)
};
