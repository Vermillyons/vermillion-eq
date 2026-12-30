#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Match.h"
#include "Presets.h"

class VEProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater, private juce::Timer
{
public:
    VEProcessor();
    ~VEProcessor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return params.getParameter ("bypass"); }

    // Everything below runs on the message thread, for the window.
    struct Snapshot { std::map<juce::String, float> v; juce::String preset; };
    Snapshot snapshot() const;
    void recall (const Snapshot&);
    void remember (const juce::String& what, bool merge = false); // call before an edit; merge joins quick wheel or key steps into one
    void undo(); void redo();
    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }
    void loadPreset (int index);
    int presetIndex() const;
    static juce::File presetFolder();
    bool savePreset (const juce::File&); bool openPreset (const juce::File&);
    void compare (int slot);
    int slot() const { return ab; }
    float value (const juce::String& id) const { return params.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float plain);
    ve::Settings settings() const;

    enum class Match { off, listening, done, quiet };
    void toggleMatch();
    Match match = Match::off;
    void pump(); // moves audio into the spectra; also called by tests

    juce::AudioProcessorValueTreeState params;
    ve::Meters meters; ve::Analyser analyser; int pictures = 0;
    juce::String presetName { "Default" };
    int windowWidth = 1024; bool extended = true;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void timerCallback() override { pump(); }
    juce::ValueTree toTree (const Snapshot&, const juce::Identifier&) const;
    Snapshot fromTree (const juce::ValueTree&) const;

    ve::Engine engine; bool prepared = false; juce::uint32 matchStart = 0, matchEnd = 0;
    std::map<juce::String, std::atomic<float>*> raw; std::array<std::atomic<float>*, 28> fastRaw {};
    std::vector<Snapshot> past, future; Snapshot other; int ab = 0;
    juce::String lastEdit; juce::uint32 lastEditTime = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VEProcessor)
};
