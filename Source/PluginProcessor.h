#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"

// Sektor: a five-band frequency isolator and stereo utility. Every band has Gain, Width, polarity, Mute and Solo;
// the master section has Monitor (L / R / M / S), LR swap, Mono, Dim and Output.
class SektorProcessor : public juce::AudioProcessor
{
public:
    SektorProcessor();

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Sektor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static constexpr int numBands = 5;
    static constexpr double xoGap = 1.3;                 // every crossover stays at least this far above the one below
    // the crossovers as they really work: raw values pushed up so they keep their order
    void effectiveCrossovers (double out[4]) const;
    static const char* bandId (int b);                    // "1" .. "5"
    void resetAllToDefaults();                            // the Init button

    // for the editor: peak per band and channel since the last call, and the stereo correlation (-1 .. +1)
    float takeBandPeak (int band, int ch) { return bandPeak[band][ch].exchange (0.0f, std::memory_order_relaxed); }
    float correlation() const { return corr.load (std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> editorWidth { 860 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateCrossovers (bool force);

    struct Band
    {
        std::atomic<float> *pGain, *pWidth, *pPhase, *pMute, *pSolo;
        float gain = 1.0f, width = 1.0f, phase = 1.0f, gate = 1.0f;     // smoothed
    };
    Band band[numBands];
    std::atomic<float> *pXo[4], *pSlope, *pMonitor, *pSwap, *pMono, *pDim, *pDimDb, *pOut, *pBypass;

    sektor::Xo xo[4];
    double sr = 48000.0;
    double fSm[4] = { 60.0, 130.0, 1300.0, 6000.0 };
    double fApplied[4] = { 0.0, 0.0, 0.0, 0.0 };
    int slopeApplied = -1;
    float swapSm = 0.0f, monoSm = 0.0f, dimSm = 1.0f, outSm = 1.0f, activeSm = 1.0f;
    float monSm[4] = { 0.0f, 0.0f, 0.0f, 0.0f };                         // L, R, M, S listening weights
    double eLL = 0.0, eRR = 0.0, eLR = 0.0;

    std::atomic<float> bandPeak[numBands][2];
    std::atomic<float> corr { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SektorProcessor)
};
