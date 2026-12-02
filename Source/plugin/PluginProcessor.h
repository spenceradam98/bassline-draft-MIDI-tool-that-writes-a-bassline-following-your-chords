#pragma once

#include "BassEngine.h"
#include "Presets.h"
#include "PreviewBass.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace bld
{

class BasslineProcessor : public juce::AudioProcessor
{
public:
    BasslineProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bassline Draft"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor (message thread) ----
    juce::AudioProcessorValueTreeState params;
    Settings currentSettings() const;
    void loadPreset (const Preset& p);
    Preset makePreset (const juce::String& name, const juce::String& category) const;
    void newSeed();

    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresetFiles() const;
    bool saveUserPreset (const juce::String& name);
    bool loadPresetFile (const juce::File& f);

    // Writes the last `bars` bars that played (or, if nothing has played yet, a rendered clip
    // over the held chord or the demo progression) to a .mid file and returns it.
    juce::File exportClip (int bars);

    BassEngine& engine() { return eng; }
    juce::String presetName { "Init" };
    int themeIndex = 0;
    std::atomic<uint32_t> seed { 1 };
    std::atomic<int> outputActivity { 0 };
    std::atomic<double> lastBpm { 120.0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties makeBuses();
    float p (const char* id) const { return params.getRawParameterValue (id)->load(); }
    void setParam (const char* id, float plainValue);

    BassEngine eng;
    PreviewBass preview;
    juce::SpinLock engineLock;           // guards the engine's capture while the editor copies it
    std::vector<MidiEvent> midiIn, midiOut;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BasslineProcessor)
};

} // namespace bld
