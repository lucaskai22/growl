#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class GrowlKnobProcessor : public juce::AudioProcessor
{
public:
    GrowlKnobProcessor();
    ~GrowlKnobProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Growl Knob"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int maxCh = 2;

    // Filtros (cada uno guarda estado por canal)
    juce::dsp::StateVariableTPTFilter<float> lpPitch, lpSub, hpMid, lpMid, hpNoise;

    // Estado por canal
    bool  schmittHigh[maxCh] {};
    bool  flip[maxCh] {};
    float square[maxCh] {};
    float pitchEnv[maxCh] {};
    float ampEnv[maxCh] {};

    float lfoPhase = 0.0f;
    float lfoInc = 0.0f;
    float envAtk = 0.0f, envRel = 0.0f, pitchEnvCoef = 0.0f, squareCoef = 0.0f;

    juce::SmoothedValue<float> growlSmoothed;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrowlKnobProcessor)
};

class GrowlKnobEditor : public juce::AudioProcessorEditor
{
public:
    explicit GrowlKnobEditor (GrowlKnobProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider knob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label title;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};
