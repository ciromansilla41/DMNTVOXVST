#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;
using namespace vp;

APVTS::ParameterLayout VoxDmntProcessor::createLayout()
{
    APVTS::ParameterLayout layout;

    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        const Def& d = defs[i];
        const juce::ParameterID pid { d.id, 1 };
        const juce::String name = juce::String (moduleNames[d.module]) + " " + d.name;

        switch (d.kind)
        {
            case Knob:
            {
                juce::NormalisableRange<float> range (d.mn, d.mx, 0.001f);
                if (d.centre > 0.0f)
                    range.setSkewForCentre (d.centre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, name, range, d.def));
                break;
            }
            case Toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, name, d.def > 0.5f));
                break;
            case Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (
                    pid, name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
                break;
        }
    }
    return layout;
}

VoxDmntProcessor::VoxDmntProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOXDMNT", createLayout())
{
    for (int i = 0; i < NUM_PARAMS; ++i)
        raw[i] = apvts.getRawParameterValue (defs[i].id);
}

bool VoxDmntProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VoxDmntProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;

    const int window = 2 * (int) std::lround (sr * 0.020);   // ~40 ms, par
    for (int ch = 0; ch < 2; ++ch)
    {
        shifter[ch].prepare (window);
        hp[ch].reset(); mud[ch].reset(); air[ch].reset(); toneLp[ch].reset();
    }
    detector.prepare (sr);
    gate.prepare (sr);
    comp.prepare (sr);
    deess.prepare (sr);
    delay.prepare (sr);
    reverb.prepare (sr);
    limiter.prepare (sr);

    voices[0][0].prepare (sr, 18.0f, 4.0f, 0.35f, 0.00f);
    voices[0][1].prepare (sr, 27.0f, 5.0f, 0.27f, 0.50f);
    voices[1][0].prepare (sr, 21.0f, 4.0f, 0.31f, 0.25f);
    voices[1][1].prepare (sr, 30.0f, 5.0f, 0.23f, 0.75f);

    setLatencySamples (window / 2 + limiter.latency());

    corrTarget = corrSm = shiftSm = 0.0f;
    unvoicedHops = 0;

    const int modOn[numModules] = { TUNE_ON, GATE_ON, EQ_ON, COMP_ON, DS_ON, DRV_ON, MOD_ON, VERB_ON, LIM_ON };
    for (int m = 0; m < numModules; ++m)
        blend[m].v = P (modOn[m]) > 0.5f ? 1.0f : 0.0f;

    sDrive.v   = P (DRIVE);
    sDouble.v  = P (DOUBLE);
    sDlyMix.v  = P (DLY_MIX);
    sVerbMix.v = P (VERB_MIX);
    sLimGain.v = vox::dbToLin (P (LIM_GAIN));
}

void VoxDmntProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n <= 0)
        return;

    float* data[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    // ---- parametros del bloque
    const bool on[numModules] = { P (TUNE_ON) > 0.5f, P (GATE_ON) > 0.5f, P (EQ_ON) > 0.5f, P (COMP_ON) > 0.5f,
                                  P (DS_ON) > 0.5f,   P (DRV_ON) > 0.5f,  P (MOD_ON) > 0.5f, P (VERB_ON) > 0.5f,
                                  P (LIM_ON) > 0.5f };

    const int   key      = (int) P (KEY);
    const int   scale    = (int) P (SCALE);
    const float amount   = P (AMOUNT);
    const float shiftT   = P (SHIFT);
    const float speed    = P (SPEED);
    const float retuneMs = 2.0f + 400.0f * (1.0f - speed) * (1.0f - speed);
    const float corrC    = 1.0f - vox::onePoleCoef (retuneMs, sr);
    const float shiftC   = 1.0f - vox::onePoleCoef (20.0f, sr);
    const float blendC   = 1.0f - vox::onePoleCoef (10.0f, sr);
    const float paramC   = 1.0f - vox::onePoleCoef (30.0f, sr);

    gate.set (P (GATE_THR), P (GATE_REL));

    for (int c = 0; c < 2; ++c)
    {
        hp[c].setHighpass (sr, P (LOWCUT));
        mud[c].setPeaking (sr, 350.0f, 1.0f, P (MUD));
        air[c].setHighShelf (sr, 10000.0f, P (AIR));
    }

    comp.set (P (COMP_THR), P (COMP_RATIO), P (COMP_GAIN));
    deess.set (P (DS_FREQ), P (DS_AMT));

    const float driveT  = P (DRIVE);
    const float toneC   = vox::toneCoeff (P (TONE), sr);
    const float doubleT = P (DOUBLE);
    const float dlyMixT = P (DLY_MIX);
    const float dlyFb   = std::min (0.9f, P (DLY_FB));
    delay.setTimeMs (P (DLY_TIME));
    reverb.setParams (P (DECAY), P (PREDELAY));
    const float verbMixT = P (VERB_MIX);
    const float ceilLin  = vox::dbToLin (P (CEIL));
    const float limGainT = vox::dbToLin (P (LIM_GAIN));

    // mezcla suave de un modulo: out = in + b * (procesado - in)
    auto blendIn = [&] (int m, float& l, float& r, float pl, float pr)
    {
        const float b = blend[m].next (on[m] ? 1.0f : 0.0f, blendC);
        l += b * (pl - l);
        r += b * (pr - r);
    };

    for (int i = 0; i < n; ++i)
    {
        const float inL = data[0][i], inR = data[1][i];

        // ---- 1) TUNE: detector -> correccion -> cambio de tono
        float f0 = 0.0f;
        if (detector.push (0.5f * (inL + inR), f0))
        {
            if (f0 > 40.0f)
            {
                const float midi   = 69.0f + 12.0f * std::log2 (f0 / 440.0f);
                const float target = vox::snapToScale (midi, key, scale);
                corrTarget = std::max (-2.5f, std::min (2.5f, target - midi));
                unvoicedHops = 0;
            }
            else if (++unvoicedHops > 6)
                corrTarget = 0.0f;
        }
        corrSm  += ((on[0] ? corrTarget * amount : 0.0f) - corrSm) * corrC;
        shiftSm += ((on[0] ? shiftT : 0.0f) - shiftSm) * shiftC;
        const float ratio = std::exp2 ((corrSm + shiftSm) / 12.0f);

        float l = shifter[0].process (inL, ratio);
        float r = shifter[1].process (inR, ratio);

        // ---- 2) GATE
        { float pl = l, pr = r; gate.process (pl, pr); blendIn (1, l, r, pl, pr); }

        // ---- 3) EQ correctivo
        {
            const float pl = air[0].process (mud[0].process (hp[0].process (l)));
            const float pr = air[1].process (mud[1].process (hp[1].process (r)));
            blendIn (2, l, r, pl, pr);
        }

        // ---- 4) COMPRESOR
        { float pl = l, pr = r; comp.process (pl, pr); blendIn (3, l, r, pl, pr); }

        // ---- 5) DE-ESSER
        { float pl = l, pr = r; deess.process (pl, pr); blendIn (4, l, r, pl, pr); }

        // ---- 6) DRIVE (+ tono)
        {
            const float d = sDrive.next (driveT, paramC);
            const float pl = toneLp[0].process (vox::saturate (l, d), toneC);
            const float pr = toneLp[1].process (vox::saturate (r, d), toneC);
            blendIn (5, l, r, pl, pr);
        }

        // ---- 7) DOUBLE + DELAY
        {
            const float dbl = sDouble.next (doubleT, paramC);
            const float dm  = sDlyMix.next (dlyMixT, paramC);
            const float a0 = voices[0][0].process (l), a1 = voices[0][1].process (l);
            const float b0 = voices[1][0].process (r), b1 = voices[1][1].process (r);
            const float comp2 = 1.0f / (1.0f + 0.5f * dbl);
            float pl = (l + 0.5f * dbl * (a0 + a1)) * comp2;
            float pr = (r + 0.5f * dbl * (b0 + b1)) * comp2;
            float wl = 0.0f, wr = 0.0f;
            delay.process (l, r, dlyFb, wl, wr);
            pl += dm * wl;
            pr += dm * wr;
            blendIn (6, l, r, pl, pr);
        }

        // ---- 8) VERB (envio: voz seca + cola)
        {
            const float vm = sVerbMix.next (verbMixT, paramC);
            float vl = 0.0f, vr = 0.0f;
            reverb.process (l, r, vl, vr);
            blendIn (7, l, r, l + 0.5f * vm * vl, r + 0.5f * vm * vr);
        }

        // ---- 9) LIMITER (con ganancia de entrada)
        {
            const float gIn = sLimGain.next (on[8] ? limGainT : 1.0f, paramC);
            l *= gIn; r *= gIn;
            limiter.process (l, r, ceilLin, on[8]);
        }

        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        data[0][i] = l;
        data[1][i] = r;
    }
}

juce::AudioProcessorEditor* VoxDmntProcessor::createEditor()
{
    return new VoxDmntEditor (*this);
}

void VoxDmntProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxDmntProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxDmntProcessor();
}
