#include "PluginProcessor.h"
#include "PluginEditor.h"
using APVTS = juce::AudioProcessorValueTreeState;

static const char* const ids[28] { "input", "drive", "colour", "output", "g1", "g2", "g3", "g4", "w1", "w2", "w3", "w4", "f1", "f2", "f3", "f4", "on1", "on2", "on3", "on4",
                                   "lowcut", "highcut", "slope", "process", "listen", "os", "preamp", "bypass" };

APVTS::ParameterLayout VEProcessor::layout()
{
    using namespace juce; APVTS::ParameterLayout l;
    auto dB = [] (float v, int) { const auto s = String (std::abs (v), 1); return (s == "0.0" ? "" : v < 0 ? "-" : "+") + s + " dB"; };
    auto pct = [] (float v, int) { return String (roundToInt (v)) + "%"; };
    auto oct = [] (float v, int) { return String (v, 1) + " oct"; };
    auto num = [&] (const String& id, const String& name, float lo, float hi, float step, float def, auto show)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def, AudioParameterFloatAttributes().withStringFromValueFunction (show).withValueFromStringFunction ([] (const String& t) { return t.replaceCharacter ((juce_wchar) 0x2212, '-').getFloatValue(); }))); };
    auto pick = [&] (const String& id, const String& name, const StringArray& c, int def, bool automate = true) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def, AudioParameterChoiceAttributes().withAutomatable (automate))); };
    auto flag = [&] (const String& id, const String& name, bool def, bool automate = true) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def, AudioParameterBoolAttributes().withAutomatable (automate))); };
    num ("input", "Input", -24, 24, 0.1f, 0, dB); num ("drive", "Drive", 0, 100, 0.1f, 50, pct); num ("colour", "Colour", 0, 100, 0.1f, 50, pct); flag ("preamp", "Preamp", true);
    const StringArray names { "Low", "Low mid", "High mid", "High" };
    const StringArray choices[4] { { "20 Hz", "40 Hz", "60 Hz" }, { "80 Hz", "120 Hz" }, { "440 Hz to 12 kHz", "620 Hz to 8 kHz", "870 Hz to 6.4 kHz" }, { "15 kHz", "20 kHz", "50 kHz" } };
    const int defs[4] { 2, 0, 1, 1 };
    for (int i = 0; i < 4; ++i)
    {
        const String n (i + 1);
        num ("g" + n, names[i] + " gain", -12, 12, 0.1f, 0, dB); pick ("f" + n, names[i] + (i == 2 ? " span" : " frequency"), choices[i], defs[i]);
        num ("w" + n, names[i] + " width", 1, 3, 0.05f, 2, oct); flag ("on" + n, names[i] + " on", true);
    }
    pick ("lowcut", "Low cut", { "Off", "25 Hz", "33 Hz", "40 Hz" }, 0); pick ("highcut", "High cut", { "Off", "24 kHz", "20 kHz", "17 kHz" }, 0); pick ("slope", "Cut slope", { "6 dB", "12 dB" }, 0);
    pick ("process", "Process", { "Stereo", "Mid", "Side" }, 0); pick ("listen", "Listen", { "Stereo", "Mid", "Side", "Only the change" }, 0);
    num ("output", "Output", -24, 24, 0.1f, 0, dB); pick ("os", "Oversampling", { "Off", "2x", "4x" }, 1, false); flag ("focus", "Focus x2", false, false); flag ("bypass", "Bypass", false);
    return l;
}

VEProcessor::VEProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "VermillionEQ", layout())
{
    for (size_t i = 0; i < 28; ++i) fastRaw[i] = params.getRawParameterValue (ids[i]);
    params.addParameterListener ("os", this); other = snapshot(); startTimerHz (30);
}
VEProcessor::~VEProcessor() { stopTimer(); params.removeParameterListener ("os", this); cancelPendingUpdate(); }

ve::Settings VEProcessor::settings() const
{
    auto f = [this] (size_t i) { return fastRaw[i]->load (std::memory_order_relaxed); }; auto n = [&] (size_t i) { return juce::roundToInt (f (i)); };
    ve::Settings s; s.inputDb = f (0); s.drive = f (1); s.colour = f (2); s.outputDb = f (3);
    for (size_t i = 0; i < 4; ++i) { s.gain[i] = f (4 + i); s.width[i] = f (8 + i); s.choice[i] = n (12 + i); s.on[i] = f (16 + i) > 0.5f; }
    s.lowCut = n (20); s.highCut = n (21); s.slope = n (22); s.process = n (23); s.listen = n (24); s.oversampling = n (25); s.preamp = f (26) > 0.5f; s.bypass = f (27) > 0.5f;
    return s;
}
bool VEProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}
void VEProcessor::prepareToPlay (double rate, int block)
{
    const auto s = settings(); engine.prepare (rate, block, getTotalNumOutputChannels(), s); analyser.prepare (rate); prepared = true; setLatencySamples (engine.latencyFor (s.oversampling));
}
void VEProcessor::handleAsyncUpdate() { if (prepared) setLatencySamples (engine.latencyFor (juce::roundToInt (value ("os")))); }
void VEProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (prepared && b.getNumChannels() >= getTotalNumOutputChannels()) engine.process (b, settings(), meters);
}

void VEProcessor::set (const juce::String& id, float plain)
{
    if (auto* p = params.getParameter (id)) { const float v = p->convertTo0to1 (plain); if (v != p->getValue()) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); } }
}
void VEProcessor::toggleMatch()
{
    if (match == Match::listening) { analyser.stopMatch(); match = Match::off; return; }
    analyser.startMatch(); match = Match::listening; matchStart = juce::Time::getMillisecondCounter();
}
void VEProcessor::pump()
{
    if (analyser.update (meters.tap)) ++pictures;
    const auto now = juce::Time::getMillisecondCounter();
    if (match == Match::listening)
    {
        if (analyser.heardEnough())
        {
            const auto m = ve::matchBands (analyser.heard()); analyser.stopMatch(); lastEdit.clear(); remember ("match"); lastEdit.clear();
            for (int i = 0; i < 4; ++i) { const juce::String n (i + 1); set ("g" + n, (float) m.gain[(size_t) i]); set ("f" + n, (float) m.choice[(size_t) i]); set ("w" + n, 2); set ("on" + n, 1); }
            presetName = "Matched"; match = Match::done; matchEnd = now;
        }
        else if (now - matchStart > 20000) { analyser.stopMatch(); match = Match::quiet; matchEnd = now; }
    }
    else if (match != Match::off && now - matchEnd > 3000) match = Match::off;
}

VEProcessor::Snapshot VEProcessor::snapshot() const
{
    Snapshot s; s.preset = presetName;
    for (auto* p : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) s.v[r->getParameterID()] = r->getValue();
    return s;
}
void VEProcessor::recall (const Snapshot& s)
{
    for (auto& [id, v] : s.v) if (auto* p = params.getParameter (id); p != nullptr && p->getValue() != v) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    presetName = s.preset;
}
void VEProcessor::remember (const juce::String& what, bool merge)
{
    const auto now = juce::Time::getMillisecondCounter(); const bool same = merge && what == lastEdit && now - lastEditTime < 600;
    lastEdit = what; lastEditTime = now; if (same) return;
    past.push_back (snapshot()); future.clear(); if (past.size() > 60) past.erase (past.begin());
}
void VEProcessor::undo() { if (past.empty()) return; future.push_back (snapshot()); const auto s = past.back(); past.pop_back(); recall (s); lastEdit.clear(); }
void VEProcessor::redo() { if (future.empty()) return; past.push_back (snapshot()); const auto s = future.back(); future.pop_back(); recall (s); lastEdit.clear(); }

void VEProcessor::loadPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) ve::presets.size())) return;
    lastEdit.clear(); remember ("preset"); lastEdit.clear();
    const auto& p = ve::presets[(size_t) i]; auto s = snapshot(); s.preset = p.name;
    auto put = [&] (const juce::String& id, float v) { s.v[id] = params.getParameter (id)->convertTo0to1 (v); };
    for (int b = 0; b < 4; ++b) { const juce::String n (b + 1); put ("g" + n, p.gain[(size_t) b]); put ("f" + n, (float) p.choice[(size_t) b]); put ("w" + n, 2); put ("on" + n, 1); }
    put ("input", p.input); put ("drive", p.drive); put ("colour", p.colour); put ("preamp", 1); put ("output", p.output);
    put ("lowcut", (float) p.lowCut); put ("highcut", (float) p.highCut); put ("slope", 0);
    recall (s);
}
int VEProcessor::presetIndex() const { for (size_t i = 0; i < ve::presets.size(); ++i) if (presetName == ve::presets[i].name) return (int) i; return -1; }
void VEProcessor::compare (int s) { if (s == ab) return; auto now = snapshot(); recall (other); other = std::move (now); ab = s; past.clear(); future.clear(); }

juce::File VEProcessor::presetFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Vermillyons/Vermillion EQ");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Vermillyons/Vermillion EQ");
   #endif
}
bool VEProcessor::savePreset (const juce::File& f)
{
    presetName = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory();
    const auto xml = toTree (snapshot(), "VermillionPreset").createXml(); return xml != nullptr && xml->writeTo (f);
}
bool VEProcessor::openPreset (const juce::File& f)
{
    const auto xml = juce::parseXML (f); if (xml == nullptr) return false;
    const auto t = juce::ValueTree::fromXml (*xml); if (! t.hasType ("VermillionPreset")) return false;
    lastEdit.clear(); remember ("preset"); lastEdit.clear(); auto s = fromTree (t); s.preset = f.getFileNameWithoutExtension(); recall (s); return true;
}

juce::ValueTree VEProcessor::toTree (const Snapshot& s, const juce::Identifier& id) const
{ juce::ValueTree t (id); t.setProperty ("preset", s.preset, nullptr); for (auto& [k, v] : s.v) t.setProperty (k, v, nullptr); return t; }
VEProcessor::Snapshot VEProcessor::fromTree (const juce::ValueTree& t) const
{
    auto s = snapshot(); s.preset = t.getProperty ("preset", "Default").toString();
    for (auto& [k, v] : s.v) if (t.hasProperty (k)) { const auto x = (float) (double) t.getProperty (k); if (std::isfinite (x)) v = juce::jlimit (0.0f, 1.0f, x); }
    return s;
}
void VEProcessor::getStateInformation (juce::MemoryBlock& out)
{
    juce::ValueTree t ("VermillionEQState"); t.setProperty ("version", 1, nullptr); t.setProperty ("slot", ab, nullptr); t.setProperty ("width", windowWidth, nullptr); t.setProperty ("extended", extended, nullptr);
    t.appendChild (toTree (snapshot(), "current"), nullptr); t.appendChild (toTree (other, "other"), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, out);
}
void VEProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size); if (xml == nullptr) return;
    const auto t = juce::ValueTree::fromXml (*xml); if (! t.hasType ("VermillionEQState")) return;
    ab = (int) t.getProperty ("slot", 0) == 1 ? 1 : 0; windowWidth = juce::jlimit (768, 1920, (int) t.getProperty ("width", 1024)); extended = t.getProperty ("extended", true);
    if (auto o = t.getChildWithName ("other"); o.isValid()) other = fromTree (o);
    if (auto c = t.getChildWithName ("current"); c.isValid()) { const auto s = fromTree (c); for (auto& [id, v] : s.v) if (auto* p = params.getParameter (id)) p->setValueNotifyingHost (v); presetName = s.preset; }
}
juce::AudioProcessorEditor* VEProcessor::createEditor() { return new VEEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VEProcessor(); }
