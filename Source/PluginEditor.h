#pragma once
#include "PluginProcessor.h"

struct Look : juce::LookAndFeel_V4
{
    Look();
    juce::Font text (float px, bool bold = false) const; juce::Font title (float px) const;
    juce::Font getPopupMenuFont() override { return text (16.0f); }
    juce::Typeface::Ptr medium, semi, tenor;
};
struct Panel;

// Turned-metal knob faces, painted once and reused at every angle.
struct KnobArt { void make (float diameter, int ridges, float pixels); void draw (juce::Graphics&, juce::Point<float> centre, float degrees) const; float d = 0; juce::Image face, edge; };

/** A knob for one parameter: drag, Shift for fine moves, wheel, arrow keys, double-click to type, Alt-click to reset. */
struct Knob : juce::Component, juce::SettableTooltipClient
{
    Knob (Panel&, const juce::String& id, const juce::String& label, juce::Colour, bool big);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override; void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    juce::Range<float> range() const; float position() const; void nudge (float by);
    Panel& panel; juce::String id, label; juce::Colour colour; bool big, gain; juce::RangedAudioParameter& param; juce::ParameterAttachment attach;
    float value = 0, from = 0; int lastY = 0; bool dragging = false; std::unique_ptr<juce::TextEditor> entry;
};
/** A click-stop switch with its positions printed around it. */
struct Selector : juce::Component
{
    Selector (Panel&, const juce::String& id, const juce::String& label, juce::StringArray marks);
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    float angle (int i) const; juce::Point<float> mark (int i) const; void choose (int i);
    Panel& panel; juce::String id, label; juce::StringArray marks; juce::RangedAudioParameter& param; juce::ParameterAttachment attach; int index = 0;
};
/** Lamps, keys and glass buttons. */
struct Push : juce::Button
{
    enum Kind { lamp, lampRight, key, power, glass, name, left, right };
    Push (Panel&, const juce::String& text, Kind, juce::Colour); void paintButton (juce::Graphics&, bool, bool) override;
    Panel& panel; Kind kind; juce::Colour colour; juce::String extra; bool lit = false;
};
struct Graph : juce::Component
{
    explicit Graph (Panel&); void paint (juce::Graphics&) override; void refresh();
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override;
    juce::Point<float> node (int band) const; int nodeAt (juce::Point<float>) const;
    Panel& panel; ve::Settings s; juce::Path petals[4], total, before, after; int picture = -1, held = -1; bool first = true; float startGain = 0; int startChoice = 0;
};
struct Needle : juce::Component { Needle (Panel& p, const juce::String& n) : panel (p), name (n) { setInterceptsMouseClicks (false, false); setTitle (n + " level"); } void paint (juce::Graphics&) override; void refresh (float db); Panel& panel; juce::String name; float pos = 0, shown = -1; };

struct Panel : juce::Component
{
    explicit Panel (VEProcessor&); ~Panel() override;
    void paint (juce::Graphics&) override; void refresh(); void arrange(); void presetMenu(); void flip (const juce::String& id); void choose (const juce::String& id, int value);
    int fullHeight() const { return proc.extended ? 888 : 592; }
    VEProcessor& proc; Look look; juce::Image backdrop; float backdropScale = 0; int backdropHeight = 0;
    KnobArt bigArt, smallArt; float artScale = 0;
    std::vector<std::unique_ptr<Knob>> knobs; std::vector<std::unique_ptr<Selector>> selectors; std::vector<std::unique_ptr<Push>> lamps, keys;
    Graph graph; Needle needleIn, needleOut; Push standard, extended, prev, next, preset, undo, redo, a, b, focus, match, power;
    std::function<void()> onViewChange; std::unique_ptr<juce::FileChooser> chooser;
};
class VEEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VEEditor (VEProcessor&); ~VEEditor() override { stopTimer(); }
    void resized() override; void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff161518)); }
    void refresh() { panel.refresh(); }
    Panel panel;
private:
    void applyView(); void timerCallback() override { panel.refresh(); }
    VEProcessor& proc; juce::TooltipWindow tips { this, 900 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VEEditor)
};
