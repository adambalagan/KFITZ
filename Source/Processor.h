#pragma once
#include "Engine.h"
#include "Params.h"
#include <set>

class KfitzProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    KfitzProcessor();
    ~KfitzProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "KFITZ"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the window (message thread)
    void loadPatch (int index);
    void resetSound();
    bool patchEdited() const;
    bool isLocked (const juce::String& id) const { return locks.count (id) > 0; }
    void setLocked (const juce::String& id, bool);
    void unlockAll();
    const std::set<juce::String>& lockedIds() const { return locks; }
    juce::String nowPlaying() const;                 // "C1  65.4 Hz"
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyState;                 // shared with the keyboard at the bottom of the window
    int patch = 0, colour = 0, width = 600; bool keyboard = true;
    static constexpr int scopeSize = 16384;          // the last third of a second for the display
    std::atomic<float> hz { 65.4f }; std::atomic<int> note { -1 };
    std::array<std::atomic<float>, scopeSize> wave {}, turn {};      // turn runs 0 to 1 over every four waves of the note
    std::atomic<double> scopeRate { 48000 }; std::array<std::atomic<float>, 3> squeeze {};
    std::atomic<int> scopePos { 0 };

private:
    void applyPatch (int index);
    void readParams();
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { setLatencySamples (kfitz::Engine::latency (rate, (int) value ("hpMode"))); }   // only linear phase needs a long delay
    void saveExtras();
    kfitz::Engine engine;
    std::vector<std::atomic<float>*> values; double rate = 48000; int skip = 0;
    juce::AudioBuffer<float> spare;
    std::set<juce::String> locks;
    std::atomic<bool> flush { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KfitzProcessor)
};
