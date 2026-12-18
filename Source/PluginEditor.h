#pragma once
#include "PluginProcessor.h"
#include "ui/Theme.h"

// Dibujo de los ecos: izquierda arriba, derecha abajo
class EchoMap : public juce::Component
{
public:
    explicit EchoMap (HoleProcessor& q) : proc (q) {}
    void paint (juce::Graphics&) override;
private:
    HoleProcessor& proc;
};

// Mando giratorio con nombre y valor editable
class Knob : public juce::Component
{
public:
    Knob (HoleProcessor&, const juce::String& id, const juce::String& title);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String title;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Numero que se arrastra o se escribe
class Number : public juce::Slider
{
public:
    Number (HoleProcessor&, const juce::String& id, juce::Colour);
    void paint (juce::Graphics&) override;
private:
    juce::Colour col;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class HoleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HoleEditor (HoleProcessor&);
    ~HoleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int W = 1160, H = 720;

private:
    struct Panel : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics& g) override { draw (g); } };
    void timerCallback() override;
    void fillPresets();
    void openSysex();
    void paintPanel (juce::Graphics&);

    HoleProcessor& proc;
    HoleLookAndFeel look;
    Panel panel;                       // todo va aqui, a 1160x720, y se escala entero
    EchoMap map;
    juce::ComboBox presets;
    Pill sysexBtn { juce::String::fromUTF8 ("Abrir SysEx…") }, link { "Enlazar L y R" }, eqBtn { "EQ" };
    juce::OwnedArray<Knob> main, eq, out;
    juce::OwnedArray<Number> nums;     // reverb level y los 7 ecos
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label note;
    bool linking = false;
    juce::String shown;
    int noteTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoleEditor)
};
