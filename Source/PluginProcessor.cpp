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

        switch (d.kind)
        {
            case Knob:
            {
                juce::NormalisableRange<float> range (d.mn, d.mx, 0.001f);
                if (d.centre > 0.0f)
                    range.setSkewForCentre (d.centre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, range, d.def));
                break;
            }
            case Toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
                break;
            case Choice:
            case Stepped:
            case Radio:
                layout.add (std::make_unique<juce::AudioParameterChoice> (
                    pid, d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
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
    for (auto& w : wave)
        w.store (0.0f);
}

bool VoxDmntProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VoxDmntProcessor::applyPreset (int index, bool includeKey)
{
    if (index < 0 || index >= numPresets)
        return;

    // 1) todo a valores por defecto (salvo Key/Scale)
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        if (! includeKey && (i == KEY || i == SCALE))
            continue;
        if (auto* p = apvts.getParameter (defs[i].id))
            p->setValueNotifyingHost (p->getDefaultValue());
    }
    // 2) valores del preset
    const Preset& pr = presets[index];
    for (int k = 0; k < pr.n; ++k)
        if (auto* p = apvts.getParameter (defs[pr.pv[k].id].id))
            p->setValueNotifyingHost (p->convertTo0to1 (pr.pv[k].v));
}

void VoxDmntProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;

    const int window = 2 * (int) std::lround (sr * 0.017);   // ~34 ms, par
    halfWindow = window / 2;

    nr.prepare (sr);
    tune.prepare (sr, window);
    rvox.prepare (sr);
    eq.prepare (sr);
    comp.prepare (sr);
    deess.prepare (sr);
    air.prepare (sr);
    dbl.prepare (sr);
    chorus.prepare (sr);
    delay.prepare (sr);
    reverb.prepare (sr);
    limiter.prepare (sr);

    dryDelay = nr.latency() + halfWindow;
    for (int c = 0; c < 2; ++c)
        dryRing[c].assign ((size_t) dryDelay + 4, 0.0f);
    dryW = 0;

    setLatencySamples (dryDelay + limiter.latency());

    const int flags[NUM_B] = { RV_ON, EQ_ON, COMP_ON, DS_ON, AIR_ON, DBL_ON, CHO_ON, DLY_ON, VERB_ON };
    for (int m = 0; m < NUM_B; ++m) bl[m].v = P (flags[m]) > 0.5f ? 1.0f : 0.0f;

    sDblMix.v = P (DBL_MIX);  sChoMix.v = P (CHO_MIX);  sDlyMix.v = P (DLY_MIX);  sVerbMix.v = P (VERB_MIX);  sMix.v = P (MIX);
    sIn.v  = vox::dbToLin (P (IN_GAIN));
    sOut.v = vox::dbToLin (P (OUT_GAIN));
    sLimGain.v = P (LIM_ON) > 0.5f ? vox::dbToLin (P (LIM_GAIN)) : 1.0f;

    waveStep = std::max (1, (int) (sr / 90.0));
    waveCount = 0; wavePeak = 0.0f;
}

void VoxDmntProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n <= 0)
        return;

    float* data[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    // ---- tempo del host (FL Studio lo entrega); 140 BPM si no hay
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0)
                    bpm = *b;
    const float quarterSec = (float) (60.0 / bpm);

    // ---- parametros del bloque
    const bool on[NUM_B] = { P (RV_ON) > 0.5f, P (EQ_ON) > 0.5f, P (COMP_ON) > 0.5f, P (DS_ON) > 0.5f, P (AIR_ON) > 0.5f,
                             P (DBL_ON) > 0.5f, P (CHO_ON) > 0.5f, P (DLY_ON) > 0.5f, P (VERB_ON) > 0.5f };
    const bool onLim = P (LIM_ON) > 0.5f;

    nr.set (P (NR_ON) > 0.5f ? P (NR_AMT) : 0.0f, P (NR_SENS));
    tune.setParams (P (AT_ON) > 0.5f, (int) P (MODE), (int) P (KEY), (int) P (SCALE),
                    P (RETUNE), P (FLEX), P (HUMAN), P (SHIFT));
    rvox.set (P (RV_COMP), P (RV_GATE));
    eq.set (P (EQ_HPF), P (EQ_LOW), P (EQ_MUD), P (EQ_PRES));
    comp.set (P (COMP_THR), P (COMP_RATIO), P (COMP_GAIN), P (COMP_ATK), P (COMP_REL), P (COMP_MIX));
    deess.set (P (DS_FREQ), P (DS_AMT));
    air.set (P (AIR_AMT), P (AIR_FRESH));
    dbl.set (P (DBL_SPREAD), P (DBL_WIDTH));
    chorus.set (P (CHO_RATE), 0.5f + 7.5f * P (CHO_DEPTH));

    float delayMs = vp::delayQuarters[juce::jlimit (0, 7, (int) P (DLY_TIME))] * quarterSec * 1000.0f;
    while (delayMs > 4000.0f) delayMs *= 0.5f;
    delay.setTimeMs (delayMs);
    const float dlyFb = std::min (0.9f, P (DLY_FB));

    reverb.setDamp (P (VERB_DAMP));
    reverb.setParams (juce::jlimit (0.3f, 10.0f, 0.5f * std::pow (20.0f, P (VERB_SIZE))),
                      0.125f * quarterSec * 1000.0f);   // pre-delay: 1/32 de negra

    const float ceilLin = vox::dbToLin (juce::jlimit (-6.0f, -0.1f, P (LIM_CEIL)));
    const float limGainT = onLim ? vox::dbToLin (P (LIM_GAIN)) : 1.0f;
    const float blendC  = 1.0f - vox::onePoleCoef (10.0f, sr);
    const float paramC  = 1.0f - vox::onePoleCoef (30.0f, sr);
    const float dblMixT = P (DBL_MIX), choMixT = P (CHO_MIX), dlyMixT = P (DLY_MIX), verbMixT = P (VERB_MIX), mixT = P (MIX);
    const float inT = vox::dbToLin (P (IN_GAIN)), outT = vox::dbToLin (P (OUT_GAIN));
    const int ringSize = (int) dryRing[0].size();

    auto blendIn = [&] (int m, float& l, float& r, float pl, float pr)
    {
        const float k = bl[m].next (on[m] ? 1.0f : 0.0f, blendC);
        l += k * (pl - l);
        r += k * (pr - r);
    };

    for (int i = 0; i < n; ++i)
    {
        const float gIn = sIn.next (inT, paramC);

        float l = data[0][i] * gIn;
        float r = data[1][i] * gIn;

        // senal seca alineada con la latencia de NR + AutoTune
        const int rd = (dryW - dryDelay + ringSize) % ringSize;
        dryRing[0][(size_t) dryW] = l;
        dryRing[1][(size_t) dryW] = r;
        const float dryL = dryRing[0][(size_t) rd], dryR = dryRing[1][(size_t) rd];
        if (++dryW >= ringSize) dryW = 0;

        // ---- 1) QUITARUIDO (siempre en la cadena: la latencia es constante)
        nr.process (l, r, l, r);

        // ---- 2) AUTOTUNE
        tune.process (l, r, l, r);

        // ---- 3) R-VOX (compresor de una perilla + gate)
        { float pl = l, pr = r; rvox.process (pl, pr); blendIn (B_RV, l, r, pl, pr); }

        // ---- 4) EQ (corte de graves, graves, cuerpo, presencia)
        { float pl = l, pr = r; eq.process (pl, pr); blendIn (B_EQ, l, r, pl, pr); }

        // ---- 5) COMPRESOR
        { float pl = l, pr = r; comp.process (pl, pr); blendIn (B_COMP, l, r, pl, pr); }

        // ---- 6) DE-ESSER
        { float pl = l, pr = r; deess.process (pl, pr); blendIn (B_DS, l, r, pl, pr); }

        // ---- 7) AIR + FRESH
        { float pl = l, pr = r; air.process (pl, pr); blendIn (B_AIR, l, r, pl, pr); }

        // ---- 8) DOUBLER
        {
            const float m = sDblMix.next (dblMixT, paramC);
            float pl, pr;
            dbl.process (l, r, m, pl, pr);
            blendIn (B_DBL, l, r, pl, pr);
        }

        // ---- 9) CHORUS
        {
            const float m = sChoMix.next (choMixT, paramC);
            float pl, pr;
            chorus.process (l, r, m, pl, pr);
            blendIn (B_CHO, l, r, pl, pr);
        }

        // ---- 10) DELAY (ping-pong, repeticiones que se apagan con el feedback)
        {
            const float m = sDlyMix.next (dlyMixT, paramC);
            float wl = 0.0f, wr = 0.0f;
            delay.process (l, r, dlyFb, wl, wr);
            blendIn (B_DLY, l, r, l + m * wl, r + m * wr);
        }

        // ---- 11) REVERB (envio: voz + cola)
        {
            const float m = sVerbMix.next (verbMixT, paramC);
            float vl = 0.0f, vr = 0.0f;
            reverb.process (l, r, vl, vr);
            blendIn (B_VERB, l, r, l + 0.5f * m * vl, r + 0.5f * m * vr);
        }

        // ---- mezcla global seco/mojado + salida
        {
            const float mx = sMix.next (mixT, paramC);
            const float go = sOut.next (outT, paramC);
            const float gl = sLimGain.next (limGainT, paramC);
            l = (dryL * (1.0f - mx) + l * mx) * go * gl;
            r = (dryR * (1.0f - mx) + r * mx) * go * gl;
        }

        // ---- 12) LIMITER
        limiter.process (l, r, ceilLin, onLim);

        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        data[0][i] = l;
        data[1][i] = r;

        // ---- onda para la interfaz
        wavePeak = std::max (wavePeak, std::max (std::fabs (l), std::fabs (r)));
        if (++waveCount >= waveStep)
        {
            const int pos = wavePos.load (std::memory_order_relaxed);
            wave[pos].store (wavePeak, std::memory_order_relaxed);
            wavePos.store ((pos + 1) % waveSize, std::memory_order_release);
            wavePeak = 0.0f;
            waveCount = 0;
        }
    }

    // ---- datos de afinacion para la interfaz
    const float det = tune.lastMidi();
    uiDetected.store (det);
    uiOutput.store (det < 0.0f ? -1.0f : det + tune.appliedSemis());
    uiTarget.store (tune.displayNote());
    uiAutoKey.store (tune.detectedKey());
    uiAutoScale.store (tune.detectedScale());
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
