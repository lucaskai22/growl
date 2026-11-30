#include "PluginProcessor.h"

//==============================================================================
GrowlKnobProcessor::GrowlKnobProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout GrowlKnobProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "growl", 1 }, "Growl",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    return layout;
}

//==============================================================================
void GrowlKnobProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, (juce::uint32) maxCh };

    auto setup = [&] (juce::dsp::StateVariableTPTFilter<float>& f,
                      juce::dsp::StateVariableTPTFilterType type, float freq)
    {
        f.prepare (spec);
        f.setType (type);
        f.setCutoffFrequency (freq);
        f.reset();
    };

    using T = juce::dsp::StateVariableTPTFilterType;
    setup (lpPitch, T::lowpass,  450.0f);   // aísla el fundamental para detectar el período
    setup (lpSub,   T::lowpass,  900.0f);   // cuerpo grave sobre el que se aplica el subarmónico
    setup (hpMid,   T::highpass, 400.0f);   // banda media para saturar
    setup (lpMid,   T::lowpass,  3500.0f);
    setup (hpNoise, T::highpass, 1800.0f);  // aspereza/ruido

    const float s = (float) sr;
    envAtk       = 1.0f - std::exp (-1.0f / (0.003f * s));
    envRel       = 1.0f - std::exp (-1.0f / (0.060f * s));
    pitchEnvCoef = 1.0f - std::exp (-1.0f / (0.020f * s));
    squareCoef   = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 350.0f / s);
    lfoInc       = juce::MathConstants<float>::twoPi * 52.0f / s; // rugosidad ~52 Hz

    for (int c = 0; c < maxCh; ++c)
    {
        schmittHigh[c] = false; flip[c] = false;
        square[c] = -1.0f; pitchEnv[c] = 0.0f; ampEnv[c] = 0.0f;
    }

    growlSmoothed.reset (sr, 0.03);
    growlSmoothed.setCurrentAndTargetValue (apvts.getRawParameterValue ("growl")->load());
}

bool GrowlKnobProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

//==============================================================================
void GrowlKnobProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), maxCh);
    const int n = buffer.getNumSamples();

    growlSmoothed.setTargetValue (apvts.getRawParameterValue ("growl")->load());

    for (int i = 0; i < n; ++i)
    {
        const float g = growlSmoothed.getNextValue();

        lfoPhase += lfoInc;
        if (lfoPhase > juce::MathConstants<float>::twoPi)
            lfoPhase -= juce::MathConstants<float>::twoPi;
        const float lfo = 0.5f + 0.5f * std::sin (lfoPhase);

        const float wet   = juce::jmin (1.0f, g * 40.0f);   // bypass limpio con la perilla en 0
        const float drive = 1.0f + 14.0f * g;

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            const float x = data[i];

            if (g < 0.0005f) { // evita gasto de CPU y mantiene los estados
                lpPitch.processSample (ch, x); lpSub.processSample (ch, x);
                continue;
            }

            // --- 1) Subarmónico (octava abajo tipo "analog octave") ---------
            const float lp = lpPitch.processSample (ch, x);
            pitchEnv[ch] += (std::abs (lp) - pitchEnv[ch]) * pitchEnvCoef;
            const float h = 0.25f * pitchEnv[ch] + 1e-5f;     // histéresis (Schmitt)

            if (! schmittHigh[ch] && lp > h)       { schmittHigh[ch] = true;  flip[ch] = ! flip[ch]; }
            else if (schmittHigh[ch] && lp < -h)   { schmittHigh[ch] = false; }

            square[ch] += ((flip[ch] ? 1.0f : -1.0f) - square[ch]) * squareCoef;
            const float sub = lpSub.processSample (ch, x) * square[ch];

            // --- 2) Rugosidad: modulación de amplitud rápida ----------------
            const float rough = x * (1.0f - 0.55f * g * lfo);

            // --- 3) Saturación en la banda media ----------------------------
            const float mid = lpMid.processSample (ch, hpMid.processSample (ch, x));
            const float sat = std::tanh (mid * drive) / std::sqrt (drive);

            // --- 4) Ruido modulado por la envolvente de la voz --------------
            const float a = std::abs (x);
            ampEnv[ch] += (a - ampEnv[ch]) * (a > ampEnv[ch] ? envAtk : envRel);
            const float noise = hpNoise.processSample (ch, rng.nextFloat() * 2.0f - 1.0f) * ampEnv[ch];

            // --- Mezcla -----------------------------------------------------
            float y = rough
                    + g * 1.1f  * sub
                    + g * 0.8f  * (sat - mid)
                    + g * 0.45f * noise;

            y = std::tanh (y * 1.15f) / 1.15f;  // limitador suave contra picos
            data[i] = x + (y - x) * wet;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* GrowlKnobProcessor::createEditor()
{
    return new GrowlKnobEditor (*this);
}

void GrowlKnobProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void GrowlKnobProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
GrowlKnobEditor::GrowlKnobEditor (GrowlKnobProcessor& p)
    : AudioProcessorEditor (&p), attachment (p.apvts, "growl", knob)
{
    knob.setTextValueSuffix (" %");
    knob.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)); };
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 22);
    addAndMakeVisible (knob);

    title.setText ("GROWL", juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    addAndMakeVisible (title);

    setSize (220, 260);
}

void GrowlKnobEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1b1f));
}

void GrowlKnobEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    title.setBounds (r.removeFromTop (36));
    knob.setBounds (r);
}
