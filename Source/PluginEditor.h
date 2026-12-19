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
    void arrange();                    // coloca las filas segun el tipo
    void flip (const juce::String& id);
    void openSysex();
    void paintPanel (juce::Graphics&);

    HoleProcessor& proc;
    HoleLookAndFeel look;
    Panel panel;                       // todo va aqui, a 1160x720, y se escala entero
    EchoMap map;
    juce::ComboBox presets;
    Pill sysexBtn { juce::String::fromUTF8 ("Abrir SysEx…") }, link { "Enlazar L y R" }, hallBtn { "Hall" }, roomBtn { "Room" }, plateBtn { "Plate" }, gateBtn { "Gate" }, muteE { "Mute Reflexiones" }, muteT { "Mute Cola" }, eqBtn { "EQ" }, preTab { juce::String::fromUTF8 ("Antes") }, postTab { juce::String::fromUTF8 ("Después") };
    juce::OwnedArray<Knob> main, eq, pre, out;
    juce::OwnedArray<Number> nums;     // reverb level, los 10 ecos (Hall y Room usan 7, Gate 4) y el nivel del centro del Gate
    juce::OwnedArray<Number> gateNums; // Gate: tiempo y envolvente de cada voz
    juce::OwnedArray<juce::ComboBox> gateForm;
    juce::OwnedArray<Pill> gateDir;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> gateAtt;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label note;
    bool linking = false, showPre = false;
    int shownAlgo = -1;
    juce::String shown;
    int noteTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoleEditor)
};
