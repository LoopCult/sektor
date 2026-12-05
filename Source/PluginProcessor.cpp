#include "PluginProcessor.h"
#include "PluginEditor.h"

const char* SektorProcessor::bandId (int b)
{
    static const char* ids[numBands] = { "1", "2", "3", "4", "5" };
    return ids[b];
}

juce::AudioProcessorValueTreeState::ParameterLayout SektorProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto hz = [] (float lo, float hi) { return NormalisableRange<float> (lo, hi, 1.0f, 0.4f); };
    auto hzP = [] (const char* id, const char* name, NormalisableRange<float> r, float def)
    { return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel ("Hz")); };
    l.add (hzP ("xo1", "Crossover 1", hz (20.0f, 500.0f), 60.0f));
    l.add (hzP ("xo2", "Crossover 2", hz (40.0f, 2000.0f), 130.0f));
    l.add (hzP ("xo3", "Crossover 3", hz (200.0f, 8000.0f), 1300.0f));
    l.add (hzP ("xo4", "Crossover 4", hz (800.0f, 18000.0f), 6000.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "slope", 1 }, "Slope", StringArray { "24", "12", "6" }, 0));

    for (int b = 0; b < numBands; ++b)
    {
        const String id = bandId (b), n = "Band " + id;
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "g" + id, 1 }, n + " gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "w" + id, 1 }, n + " width", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "ph" + id, 1 }, n + " polarity", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "mu" + id, 1 }, n + " mute", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "so" + id, 1 }, n + " solo", false));
    }
    // 0 = off, 1 = left, 2 = right, 3 = mid, 4 = side
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "monitor", 1 }, "Monitor", StringArray { "Off", "L", "R", "Mid", "Side" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "swap", 1 }, "LR swap", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mono", 1 }, "Mono", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "dim", 1 }, "Dim", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dimDb", 1 }, "Dim level", NormalisableRange<float> (-40.0f, -3.0f, 0.5f), -18.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

SektorProcessor::SektorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int b = 0; b < numBands; ++b)
    {
        const juce::String id = bandId (b);
        band[b].pGain  = apvts.getRawParameterValue ("g" + id);
        band[b].pWidth = apvts.getRawParameterValue ("w" + id);
        band[b].pPhase = apvts.getRawParameterValue ("ph" + id);
        band[b].pMute  = apvts.getRawParameterValue ("mu" + id);
        band[b].pSolo  = apvts.getRawParameterValue ("so" + id);
        bandPeak[b][0].store (0.0f);
        bandPeak[b][1].store (0.0f);
    }
    pXo[0] = apvts.getRawParameterValue ("xo1");
    pXo[1] = apvts.getRawParameterValue ("xo2");
    pXo[2] = apvts.getRawParameterValue ("xo3");
    pXo[3] = apvts.getRawParameterValue ("xo4");
    pSlope = apvts.getRawParameterValue ("slope");
    pMonitor = apvts.getRawParameterValue ("monitor");
    pSwap = apvts.getRawParameterValue ("swap");
    pMono = apvts.getRawParameterValue ("mono");
    pDim = apvts.getRawParameterValue ("dim");
    pDimDb = apvts.getRawParameterValue ("dimDb");
    pOut = apvts.getRawParameterValue ("out");
    pBypass = apvts.getRawParameterValue ("bypass");
}

void SektorProcessor::resetAllToDefaults()
{
    for (auto* prm : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

bool SektorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void SektorProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (int b = 0; b < numBands; ++b)
    {
        band[b].gain = std::pow (10.0f, band[b].pGain->load() / 20.0f);
        band[b].width = 1.0f + band[b].pWidth->load() / 100.0f;
        band[b].phase = band[b].pPhase->load() > 0.5f ? -1.0f : 1.0f;
        band[b].gate = 1.0f;
    }
    for (int i = 0; i < 4; ++i) { fSm[i] = pXo[i]->load(); fApplied[i] = 0.0; xo[i].reset(); }
    slopeApplied = -1;
    updateCrossovers (true);
    swapSm = pSwap->load() > 0.5f ? 1.0f : 0.0f;
    monoSm = pMono->load() > 0.5f ? 1.0f : 0.0f;
    dimSm = pDim->load() > 0.5f ? std::pow (10.0f, pDimDb->load() / 20.0f) : 1.0f;
    outSm = std::pow (10.0f, pOut->load() / 20.0f);
    activeSm = pBypass->load() > 0.5f ? 0.0f : 1.0f;
    const int mon = juce::roundToInt (pMonitor->load());
    for (int k = 0; k < 4; ++k) monSm[k] = mon == k + 1 ? 1.0f : 0.0f;
    eLL = eRR = eLR = 0.0;
}

void SektorProcessor::effectiveCrossovers (double out[4]) const
{
    for (int i = 0; i < 4; ++i) out[i] = pXo[i]->load();
    for (int i = 1; i < 4; ++i) out[i] = juce::jmax (out[i], out[i - 1] * xoGap);
}

void SektorProcessor::updateCrossovers (bool force)
{
    const int slope = juce::jlimit (0, 2, juce::roundToInt (pSlope->load()));
    // the crossovers keep their order, and stay below Nyquist
    double target[4];
    effectiveCrossovers (target);
    for (auto& t : target) t = juce::jmin (t, 0.42 * sr);

    for (int i = 0; i < 4; ++i)
    {
        fSm[i] = force ? target[i] : fSm[i] + 0.12 * (target[i] - fSm[i]);        // glide, so a dragged crossover does not zipper
        if (force || slope != slopeApplied || std::abs (fSm[i] / fApplied[i] - 1.0) > 0.002)
        {
            xo[i].setup (fSm[i], slope, sr);
            fApplied[i] = fSm[i];
        }
    }
    slopeApplied = slope;
}

void SektorProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buf.getNumSamples();
    const int chans = juce::jmin (2, buf.getNumChannels());
    if (n == 0 || chans == 0) return;

    float* chL = buf.getWritePointer (0);
    float* chR = chans > 1 ? buf.getWritePointer (1) : nullptr;

    bool anySolo = false;
    for (auto& b : band) anySolo = anySolo || b.pSolo->load() > 0.5f;
    float gainT[numBands], widthT[numBands], phaseT[numBands], gateT[numBands];
    for (int b = 0; b < numBands; ++b)
    {
        gainT[b] = std::pow (10.0f, band[b].pGain->load() / 20.0f);
        widthT[b] = 1.0f + band[b].pWidth->load() / 100.0f;
        phaseT[b] = band[b].pPhase->load() > 0.5f ? -1.0f : 1.0f;
        const bool muted = band[b].pMute->load() > 0.5f || (anySolo && band[b].pSolo->load() < 0.5f);
        gateT[b] = muted ? 0.0f : 1.0f;
    }
    const float swapT = pSwap->load() > 0.5f ? 1.0f : 0.0f, monoT = pMono->load() > 0.5f ? 1.0f : 0.0f;
    const float dimT = pDim->load() > 0.5f ? std::pow (10.0f, pDimDb->load() / 20.0f) : 1.0f;
    const float outT = std::pow (10.0f, pOut->load() / 20.0f);
    const float activeT = pBypass->load() > 0.5f ? 0.0f : 1.0f;
    const int mon = juce::roundToInt (pMonitor->load());
    const float sm = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));        // 10 ms glide for every switch and gain
    const double aC = 1.0 - std::exp (-1.0 / (0.3 * sr));                    // correlation window, 0.3 s

    float pk[numBands][2] = {};
    for (int start = 0; start < n; start += 64)
    {
        updateCrossovers (false);
        const int len = juce::jmin (64, n - start);
        for (int i = start; i < start + len; ++i)
        {
            const float in[2] = { chL[i], chR != nullptr ? chR[i] : chL[i] };

            // five bands from four crossovers; the bands that skip a crossover go through its allpass twin
            float bandIn[numBands][2];
            for (int ch = 0; ch < 2; ++ch)
            {
                float lo4, hi4, lo3, hi3, lo2, hi2, lo1, hi1;
                xo[3].split (ch, in[ch], lo4, hi4);
                xo[2].split (ch, lo4, lo3, hi3);
                xo[1].split (ch, lo3, lo2, hi2);
                xo[0].split (ch, lo2, lo1, hi1);
                bandIn[0][ch] = lo1;
                bandIn[1][ch] = hi1;
                bandIn[2][ch] = xo[0].comp (0, ch, hi2);
                bandIn[3][ch] = xo[1].comp (0, ch, xo[0].comp (1, ch, hi3));
                bandIn[4][ch] = xo[2].comp (0, ch, xo[1].comp (1, ch, xo[0].comp (2, ch, hi4)));
            }

            float wet[2] = { 0.0f, 0.0f };
            for (int b = 0; b < numBands; ++b)
            {
                auto& bd = band[b];
                bd.gain += sm * (gainT[b] - bd.gain);
                bd.width += sm * (widthT[b] - bd.width);
                bd.phase += sm * (phaseT[b] - bd.phase);
                bd.gate += sm * (gateT[b] - bd.gate);
                const float m = 0.5f * (bandIn[b][0] + bandIn[b][1]), s = 0.5f * (bandIn[b][0] - bandIn[b][1]) * bd.width;
                const float g = bd.gain * bd.gate * bd.phase;
                const float l = (m + s) * g, r = (m - s) * g;
                wet[0] += l;
                wet[1] += r;
                // the meters show what is in the band, so a muted or unsoloed band still moves
                pk[b][0] = juce::jmax (pk[b][0], std::abs ((m + s) * bd.gain));
                pk[b][1] = juce::jmax (pk[b][1], std::abs ((m - s) * bd.gain));
            }

            // master: swap, mono, monitor, dim, output
            swapSm += sm * (swapT - swapSm);
            monoSm += sm * (monoT - monoSm);
            dimSm += sm * (dimT - dimSm);
            outSm += sm * (outT - outSm);
            activeSm += sm * (activeT - activeSm);
            float l = wet[0] + (wet[1] - wet[0]) * swapSm, r = wet[1] + (wet[0] - wet[1]) * swapSm;
            const float mid0 = 0.5f * (l + r);
            l += (mid0 - l) * monoSm;
            r += (mid0 - r) * monoSm;

            eLL += aC * ((double) l * l - eLL);
            eRR += aC * ((double) r * r - eRR);
            eLR += aC * ((double) l * r - eLR);

            float mw[4], sumW = 0.0f;
            for (int k = 0; k < 4; ++k) { monSm[k] += sm * ((mon == k + 1 ? 1.0f : 0.0f) - monSm[k]); mw[k] = monSm[k]; sumW += mw[k]; }
            const float side = 0.5f * (l - r), mid = 0.5f * (l + r);
            // L plays only on the left output, R only on the right (so a centred sound audibly loses one side); M and S play on both
            const float listenL = mw[0] * l + mw[2] * mid + mw[3] * side;
            const float listenR = mw[1] * r + mw[2] * mid + mw[3] * side;
            const float offW = juce::jmax (0.0f, 1.0f - sumW);
            const float gOut = dimSm * outSm;
            const float yl = (offW * l + listenL) * gOut, yr = (offW * r + listenR) * gOut;

            chL[i] = in[0] + (yl - in[0]) * activeSm;
            if (chR != nullptr) chR[i] = in[1] + (yr - in[1]) * activeSm;
        }
    }

    auto raise = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    for (int b = 0; b < numBands; ++b) { raise (bandPeak[b][0], pk[b][0]); raise (bandPeak[b][1], pk[b][1]); }
    corr.store ((float) juce::jlimit (-1.0, 1.0, eLR / std::sqrt (eLL * eRR + 1.0e-12)), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* SektorProcessor::createEditor() { return new SektorEditor (*this); }

void SektorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("uiWidth", editorWidth.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void SektorProcessor::setStateInformation (const void* d, int size)
{
    if (auto xml = getXmlFromBinary (d, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid())
        {
            apvts.replaceState (state);
            if (state.hasProperty ("uiWidth"))
                editorWidth = (int) state.getProperty ("uiWidth");
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SektorProcessor(); }
