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
// Candado: cerrado, ese mando no cambia al elegir otro preset
class LockButton : public juce::Button
{
public:
    LockButton() : juce::Button ("candado") {}
    bool on = false;
protected:
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto c = on ? theme::acc : over ? theme::ink : theme::faint; const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const float w = b.getWidth(), x = b.getX(), y = b.getY(), h = b.getHeight();
        juce::Path arc; arc.addCentredArc (x + w * 0.5f, y + h * 0.42f, w * 0.27f, h * 0.27f, 0, -juce::MathConstants<float>::halfPi * (on ? 1.0f : 0.55f), juce::MathConstants<float>::halfPi, true);
        g.setColour (c); g.strokePath (arc, juce::PathStrokeType (1.5f)); g.fillRoundedRectangle (x + w * 0.14f, y + h * 0.42f, w * 0.72f, h * 0.52f, 1.5f);
    }
};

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
class NumberBase : public juce::Slider
{
public:
    explicit NumberBase (juce::Colour);
    void paint (juce::Graphics&) override;
private:
    juce::Colour col;
};
class Number : public NumberBase
{
public:
    Number (HoleProcessor&, const juce::String& id, juce::Colour);
private:
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Lista de ecos con scroll: tiempo y nivel de cada lado
class EcoList : public juce::Component
{
public:
    EcoList (HoleProcessor&, int set);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();                    // recoge los valores si han cambiado por otro lado
private:
    struct Table : juce::Component { int rows = 0; void paint (juce::Graphics&) override; };
    static constexpr int rowH = 26;
    HoleProcessor& proc; const int set; int seen = -1;
    juce::Viewport view; Table table;
    juce::OwnedArray<NumberBase> cells;
};

// Una de las dos reverbs de los dobles: los mandos cambian con el tipo
class SlotPanel : public juce::Component
{
public:
    SlotPanel (HoleProcessor&, int slot);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    void build (int type);
    HoleProcessor& proc; const int slot; int shown = -1;
    juce::StringArray labels; juce::Array<int> rowOf;
    juce::OwnedArray<juce::Component> cells; juce::Array<int> colOf;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> atts;
    std::unique_ptr<EcoList> list;
};

// Efecto de antes o de despues: los mandos cambian con el tipo
class FxPanel : public juce::Component
{
public:
    FxPanel (HoleProcessor&, int slot);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    void build (int type);
    HoleProcessor& proc; const int slot; int shown = -1;
    juce::StringArray labels;
    juce::OwnedArray<juce::Component> cells;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> atts;
};

class HoleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HoleEditor (HoleProcessor&);
    ~HoleEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int W = 1160, H = 720;
    enum { doSaveAs = 1, doRename, doRemove, doSysex, doFolder };
    void action (int);                 // las opciones del menu Mas

private:
    struct Panel : juce::Component { std::function<void (juce::Graphics&)> draw; void paint (juce::Graphics& g) override { draw (g); } };
    void timerCallback() override;
    void fillPresets();
    void arrange();                    // coloca las filas segun el tipo
    void flip (const juce::String& id);
    void openSysex();
    // Presets: ids del menu. 1 halls medidos, 100 los de The Hole, 1000 SysEx, 5000 los del usuario
    void choose (int id);
    void step (int by);
    enum class Ask { none, saveAs, rename, remove };       // lo que se esta preguntando en la cabecera
    void ask (Ask); void answer (bool yes); void say (const juce::String&);
    juce::TextEditor nameBox; Ask asking = Ask::none; bool replaceOk = false; juce::StringArray mine; std::vector<int> order; int currentId = 2, editedTicks = 0;
    void paintPanel (juce::Graphics&);

    HoleProcessor& proc;
    HoleLookAndFeel look;
    Panel panel;                       // todo va aqui, a 1160x720, y se escala entero
    EchoMap map;
    juce::ComboBox presets;
    Pill colorTab { "Color" }, infBtn { "Infinite" }, frzBtn { "Freeze" }, invTab { "Inversa" }, invBtn { "Inversa" }, whisBtn { "Silbidos" }, turboTab { "Turbo" }, turboBtn { "Turbo" }, msBtn { "L / R" }, blurBtn { "Difuminar" };
    std::unique_ptr<Knob> widthKnob;    // Ancho, en la pagina del ecualizador de despues
    juce::OwnedArray<Knob> turboKnobs;  // Tiempo, Feedback y Cantidad
    juce::OwnedArray<Knob> invKnobs;    // Subida y Reverb normal
    Pill prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Guardar" }, moreBtn { juce::String::fromUTF8 ("Más…") }, link { "Enlazar L y R" }, hallBtn { "Hall" }, roomBtn { "Room" }, plateBtn { "Plate" }, gateBtn { "Gate" }, earlyBtn { "Early" }, dualBtn { "Doble" }, springBtn { "Muelle" }, muteE { "Mute Reflexiones" }, muteT { "Mute Cola" }, eqBtn { "EQ" }, preTab { juce::String::fromUTF8 ("Antes") }, postTab { juce::String::fromUTF8 ("Después") }, eqPage { "EQ" }, fxPage { "Efecto" }, eqLink { "L = R" }, eqSide { "L" };
    void showStrip();                  // banda de abajo: antes o despues, ecualizador o efecto
    juce::OwnedArray<Knob> main, eq[4], out, extra;         // ecualizadores: despues L, despues R, antes L, antes R
    FxPanel fxPre, fxPost; juce::ComboBox fxType[2];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fxAtt[2];
    juce::OwnedArray<Number> nums;     // reverb level, los 10 ecos (Hall y Room usan 7, Gate 4) y el nivel del centro del Gate
    juce::OwnedArray<Number> gateNums; // Gate: tiempo y envolvente de cada voz
    juce::OwnedArray<juce::ComboBox> gateForm;
    juce::OwnedArray<Pill> gateDir;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> gateAtt;
    EcoList ecoList;                   // Early Reflection
    SlotPanel slot1, slot2;            // dobles
    juce::ComboBox type1, type2;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt1, typeAtt2;
    juce::OwnedArray<Number> pans;
    LockButton locks[3];       // Mezcla, Entrada, Salida
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label note;
    bool linking = false, showPre = false, showFx = false, eqRight = false, showColor = false, showInv = false, showTurbo = false;
    int shownAlgo = -1, shownLatency = -1; bool shownMs = false;
    juce::String shownTurbo; juce::String turboText() const;
    juce::String shown;
    int noteTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoleEditor)
};
