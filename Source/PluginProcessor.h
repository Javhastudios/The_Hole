#pragma once
#include "SysEx.h"
#include "dsp/FactoryHalls.h"
#include "dsp/Reverb.h"
#include <juce_audio_utils/juce_audio_utils.h>

class HoleProcessor : public juce::AudioProcessor
{
public:
    HoleProcessor();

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
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Presets: los de fabrica y los que vengan de un SysEx de la R7
    struct Preset { juce::String name; hole::HallParams p; bool usable = true, otherEffects = false; };
    std::vector<Preset> factory, imported;
    juce::String importedFrom, presetName;
    bool loadSysex (const juce::File&, juce::String& message);
    // El ultimo SysEx abierto se copia aqui y vuelve a estar en la lista la proxima vez
    static juce::File sysexFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("The Hole/SysEx"); }
    void restoreSysex();
    void applyPreset (const Preset&);
    hole::HallParams current() const;

    static juce::String tapId (int tap, int side, bool level) { return "t" + juce::String (tap) + (side ? "r" : "l") + (level ? "n" : "t"); }
    static juce::String gateId (int voice, char what) { return juce::String ("g") + juce::String::charToString (what) + "lrc"[voice]; }   // what: t tiempo, f forma, d direccion, e envolvente
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meter[2] { 0, 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void setParam (const juce::String& id, float v);
    float raw (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    hole::Reverb reverb;
    std::array<std::atomic<float>*, 96> all {};
    std::array<float, 96> last {};
    std::array<std::atomic<float>*, hole::numTaps * 4> taps {};
    std::array<std::atomic<float>*, 12> gateV {};       // por voz (L, R, centro): tiempo, forma, direccion, envolvente
    std::atomic<float>*gOutL, *gOutR, *gRel, *muteE, *muteT;
    std::atomic<float>*revL, *revR, *time, *scale, *presence, *high, *bassHz, *bassDb, *spread, *size, *eqOn, *eqBH, *eqBD, *eqMH, *eqMD, *eqMQ, *eqTH, *eqTD, *algo, *preOn, *preBH, *preBD, *preMH, *preMD, *preMQ, *preTH, *preTD, *mix, *gain;
    juce::SmoothedValue<float> wetS, dryS;
    juce::AudioBuffer<float> tmp;
    size_t numAll = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoleProcessor)
};
