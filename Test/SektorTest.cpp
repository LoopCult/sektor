#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <random>

using Proc = std::unique_ptr<SektorProcessor>;
constexpr double kSr = 48000.0;

static void setParam (SektorProcessor& p, const char* id, float real)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

static Proc make (int bs = 512)
{
    auto p = std::make_unique<SektorProcessor>();
    p->prepareToPlay (kSr, bs);
    return p;
}

struct Stereo { std::vector<float> l, r; };

// feeds genL(t) / genR(t), returns both output channels
static Stereo run (SektorProcessor& p, int total, const std::function<float (long)>& genL, const std::function<float (long)>& genR, int bs = 512)
{
    Stereo out;
    juce::AudioBuffer<float> buf (2, bs);
    juce::MidiBuffer midi;
    long t = 0;
    for (int done = 0; done < total; done += bs)
    {
        const int n = juce::jmin (bs, total - done);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i, ++t) { buf.setSample (0, i, genL (t)); buf.setSample (1, i, genR (t)); }
        p.processBlock (buf, midi);
        for (int i = 0; i < n; ++i) { out.l.push_back (buf.getSample (0, i)); out.r.push_back (buf.getSample (1, i)); }
    }
    return out;
}

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}
static double db (double x) { return 20.0 * std::log10 (juce::jmax (x, 1.0e-9)); }
static float sine (long t, float amp, double hz, double phase = 0.0) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) t / kSr + phase); }

static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }

// level of a steady mono tone through the plugin (left channel), in dB relative to the input
static double toneGain (SektorProcessor& p, double hz)
{
    const auto out = run (p, 72000, [hz] (long t) { return sine (t, 0.5f, hz); }, [hz] (long t) { return sine (t, 0.5f, hz); });
    return db (rms (out.l, 48000, 72000)) - db (0.5 / std::sqrt (2.0));
}

static int snapshot (const juce::File& file, int width)
{
    auto p = make();
    setParam (*p, "g3", -3.0f); setParam (*p, "w5", 60.0f); setParam (*p, "so4", 1.0f);
    if (std::getenv ("BADXO")) { setParam (*p, "xo1", 500.0f); setParam (*p, "xo2", 300.0f); }      // out-of-order crossovers: the window must show what really works
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    ed->setVisible (true);
    if (width > 0) ed->setSize (width, juce::roundToInt ((float) width * 520.0f / 860.0f));
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    long t = 0;

    // LOOP=file.wav plays a real loop instead of the synthetic signal (release screenshots)
    juce::AudioBuffer<float> loop;
    if (const char* lp = std::getenv ("LOOP"))
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> r { fm.createReaderFor (juce::File (lp)) })
        {
            loop.setSize (2, (int) r->lengthInSamples);
            r->read (&loop, 0, (int) r->lengthInSamples, 0, true, true);
            if (r->numChannels < 2) loop.copyFrom (1, 0, loop, 0, 0, loop.getNumSamples());
        }
    }
    const long loopStart = std::getenv ("START") ? (long) (juce::String (std::getenv ("START")).getDoubleValue() * kSr) : 0;

    for (int slice = 0; slice < 50; ++slice)
    {
        for (int b = 0; b < 8; ++b)
        {
            if (loop.getNumSamples() > 0)
            {
                for (int i = 0; i < 512; ++i, ++t)
                {
                    const int pos = (int) ((loopStart + t) % loop.getNumSamples());
                    buf.setSample (0, i, loop.getSample (0, pos));
                    buf.setSample (1, i, loop.getSample (1, pos));
                }
                p->processBlock (buf, midi);
                continue;
            }
            for (int i = 0; i < 512; ++i, ++t)
            {
                const double sec = (double) t / kSr, env = std::exp (-std::fmod (sec, 0.5) * 5.0);
                const float bass = (float) (0.5 * env * std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * sec));
                const float hat = 0.12f * (float) std::exp (-std::fmod (sec, 0.25) * 30.0) * u (rng);
                buf.setSample (0, i, bass + hat + sine (t, 0.1f, 1500.0));
                buf.setSample (1, i, bass - 0.5f * hat + sine (t, 0.07f, 1500.0, 0.8));
            }
            p->processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    const bool ok = out.openedOk() && juce::PNGImageFormat().writeImageToStream (img, out);
    std::printf ("snapshot %s: %s (%d x %d)\n", file.getFullPathName().toRawUTF8(), ok ? "written" : "FAILED", img.getWidth(), img.getHeight());
    ed.reset();
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File (argv[2]), argc > 3 ? juce::String (argv[3]).getIntValue() : 0);

    // 1. flat by default
    {
        bool flat = true; double worst = 0.0;
        for (double hz : { 30.0, 45.0, 60.0, 95.0, 130.0, 400.0, 1300.0, 3000.0, 6000.0, 12000.0 })
        {
            auto p = make();
            const double g = toneGain (*p, hz);
            worst = std::max (worst, std::abs (g));
            flat = flat && std::abs (g) < 0.3;
        }
        check (flat, "defaults are flat: worst deviation " + juce::String (worst, 2) + " dB (10 tones, 30 Hz to 12 kHz)");
    }

    // 2. solo isolates a band
    {
        auto p = make(); setParam (*p, "so4", 1.0f);
        const double inBand = toneGain (*p, 3000.0);
        auto q = make(); setParam (*q, "so4", 1.0f);
        const double below = toneGain (*q, 300.0);
        auto r = make(); setParam (*r, "so4", 1.0f);
        const double above = toneGain (*r, 12000.0);
        check (inBand > -1.5 && below < -30.0 && above < -30.0, "solo band 4: 3 kHz " + juce::String (inBand, 1) + " dB, 300 Hz " + juce::String (below, 1) + " dB, 12 kHz " + juce::String (above, 1) + " dB");
    }

    // 3. mute removes a band and nothing else
    {
        auto p = make(); setParam (*p, "mu3", 1.0f);
        const double muted = toneGain (*p, 500.0);
        auto q = make(); setParam (*q, "mu3", 1.0f);
        const double other = toneGain (*q, 3000.0);
        check (muted < -30.0 && std::abs (other) < 0.5, "mute band 3: 500 Hz " + juce::String (muted, 1) + " dB, 3 kHz " + juce::String (other, 1) + " dB");
    }

    // 4. band gain
    {
        auto p = make(); setParam (*p, "g3", 6.0f);
        const double up = toneGain (*p, 500.0);
        auto q = make(); setParam (*q, "g5", -6.0f);
        const double down = toneGain (*q, 12000.0);
        check (std::abs (up - 6.0) < 0.6 && std::abs (down + 6.0) < 0.6, "band gain: +6 dB at 500 Hz gives " + juce::String (up, 1) + ", -6 dB at 12 kHz gives " + juce::String (down, 1));
    }

    // 4b. crossovers keep their order: the labels and chips show the values that really work
    {
        auto p = make(); setParam (*p, "xo1", 500.0f); setParam (*p, "xo2", 300.0f); setParam (*p, "xo3", 200.0f);
        double f[4]; p->effectiveCrossovers (f);
        const bool ordered = f[0] == 500.0 && std::abs (f[1] - 650.0) < 0.5 && std::abs (f[2] - 845.0) < 0.5 && f[3] >= f[2] * 1.3 - 0.5;
        check (ordered, "crossovers out of order are pushed up: " + juce::String (f[0], 0) + " / " + juce::String (f[1], 0) + " / " + juce::String (f[2], 0) + " / " + juce::String (f[3], 0) + " Hz");
    }

    // 5. width: -100 % makes the band mono, +100 % doubles the side
    {
        auto p = make(); setParam (*p, "w3", -100.0f);
        const auto out = run (*p, 72000, [] (long t) { return sine (t, 0.4f, 500.0); }, [] (long t) { return -sine (t, 0.4f, 500.0); });
        const double sideLeft = db (rms (out.l, 48000, 72000));
        auto q = make(); setParam (*q, "w3", 100.0f);
        const auto out2 = run (*q, 72000, [] (long t) { return sine (t, 0.2f, 500.0); }, [] (long t) { return -sine (t, 0.2f, 500.0); });
        const double wide = db (rms (out2.l, 48000, 72000)) - db (0.2 / std::sqrt (2.0));
        auto r = make(); setParam (*r, "w3", -100.0f);
        const double midStays = toneGain (*r, 500.0);
        check (sideLeft < -35.0 && std::abs (wide - 6.0) < 0.6 && std::abs (midStays) < 0.5,
               "width: -100 % kills the side (" + juce::String (sideLeft, 0) + " dB), +100 % doubles it (+" + juce::String (wide, 1) + " dB), mid untouched");
    }

    // 6. polarity flip inverts a band
    {
        auto p = make(); setParam (*p, "ph3", 1.0f);
        const auto out = run (*p, 72000, [] (long t) { return sine (t, 0.5f, 500.0); }, [] (long t) { return sine (t, 0.5f, 500.0); });
        double dot = 0.0, e = 0.0;
        for (size_t i = 48000; i < 72000; ++i) { dot += (double) out.l[i] * sine ((long) i, 0.5f, 500.0); e += (double) out.l[i] * out.l[i]; }
        check (dot < 0.0 && std::abs (e) > 100.0, "polarity flip inverts the band");
    }

    // 7. monitor
    {
        auto gen = [] (long t) { return sine (t, 0.5f, 700.0); };
        auto genR = [] (long t) { return sine (t, 0.25f, 700.0); };
        auto monitorOf = [&] (int mode) { auto p = make(); setParam (*p, "monitor", (float) mode); return run (*p, 48000, gen, genR); };
        const auto l = monitorOf (1), r = monitorOf (2), m = monitorOf (3), s = monitorOf (4);
        const double lr = rms (l.l, 24000, 48000), rr = rms (r.r, 24000, 48000), mr = rms (m.l, 24000, 48000), sr = rms (s.l, 24000, 48000);
        check (std::abs (db (lr) - db (0.5 / std::sqrt (2.0))) < 0.5 && rms (l.r, 24000, 48000) < 1.0e-3, "monitor L: the left plays on the left only, the right output is silent");
        check (std::abs (db (rr) - db (0.25 / std::sqrt (2.0))) < 0.5 && rms (r.l, 24000, 48000) < 1.0e-3, "monitor R: the right plays on the right only, the left output is silent");
        check (std::abs (db (mr) - db (0.375 / std::sqrt (2.0))) < 0.5 && std::abs (db (sr) - db (0.125 / std::sqrt (2.0))) < 0.5, "monitor M and S carry mid and side");
    }

    // 7b. clicks on the monitor buttons of the master column reach the parameter
    {
        auto p = make();
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setVisible (true);
        juce::Component* grid = nullptr;
        for (auto* c : ed->getChildren()) if (c->getHeight() == 66 && c->getWidth() > 80) grid = c;
        check (grid != nullptr, "the monitor grid is found in the editor");
        if (grid != nullptr)
        {
            auto click = [&] (float fx, float fy)
            {
                const juce::Point<float> pos (fx * (float) grid->getWidth(), fy * (float) grid->getHeight());
                const auto now = juce::Time::getCurrentTime();
                juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                    grid, grid, now, pos, now, 1, false);
                grid->mouseDown (e);
                return (int) std::lround (p->apvts.getRawParameterValue ("monitor")->load());
            };
            const int l = click (0.25f, 0.25f), r = click (0.75f, 0.25f), m = click (0.25f, 0.75f), sd = click (0.75f, 0.75f);
            check (l == 1 && r == 2 && m == 3 && sd == 4, "clicks on L / R / M / S set monitor 1 / 2 / 3 / 4 (got " + juce::String (l) + " " + juce::String (r) + " " + juce::String (m) + " " + juce::String (sd) + ")");
        }
    }
    // 8. swap, mono, dim, output, bypass
    {
        auto p = make(); setParam (*p, "swap", 1.0f);
        const auto sw = run (*p, 48000, [] (long t) { return sine (t, 0.5f, 700.0); }, [] (long t) { return sine (t, 0.2f, 700.0); });
        check (std::abs (db (rms (sw.l, 24000, 48000)) - db (0.2 / std::sqrt (2.0))) < 0.5, "LR swap");

        auto q = make(); setParam (*q, "mono", 1.0f);
        const auto mo = run (*q, 48000, [] (long t) { return sine (t, 0.5f, 700.0); }, [] (long t) { return -sine (t, 0.5f, 700.0); });
        check (rms (mo.l, 24000, 48000) < 0.01, "mono sums an out-of-phase signal to silence");

        auto d = make(); setParam (*d, "dim", 1.0f);
        const double dimmed = toneGain (*d, 700.0);
        auto o = make(); setParam (*o, "out", 6.0f);
        const double up = toneGain (*o, 700.0);
        check (std::abs (dimmed + 18.0) < 0.6 && std::abs (up - 6.0) < 0.6, "dim -18 dB gives " + juce::String (dimmed, 1) + ", output +6 dB gives " + juce::String (up, 1));

        auto b = make(); setParam (*b, "bypass", 1.0f); setParam (*b, "so1", 1.0f); setParam (*b, "out", -12.0f);
        const double byp = toneGain (*b, 3000.0);
        check (std::abs (byp) < 0.05, "bypass hands the input back untouched");
    }

    // 9. phase alignment: moving a crossover or a slope does not leave a hole in the sum
    {
        bool ok = true; double worst = 0.0;
        for (int slope = 0; slope < 3; ++slope)
            for (double hz : { 50.0, 130.0, 1300.0, 6000.0, 8000.0 })
            {
                auto p = make(); setParam (*p, "slope", (float) slope);
                const double g = toneGain (*p, hz);
                worst = std::max (worst, std::abs (g));
                ok = ok && std::abs (g) < 0.8;
            }
        check (ok, "sum stays flat at every slope, also on the crossover frequencies: worst " + juce::String (worst, 2) + " dB");
    }

    // 10. correlation meter
    {
        auto p = make();
        run (*p, 48000, [] (long t) { return sine (t, 0.5f, 400.0); }, [] (long t) { return sine (t, 0.5f, 400.0); });
        const float inPhase = p->correlation();
        auto q = make();
        run (*q, 48000, [] (long t) { return sine (t, 0.5f, 400.0); }, [] (long t) { return -sine (t, 0.5f, 400.0); });
        check (inPhase > 0.95f && q->correlation() < -0.95f, "correlation: " + juce::String (inPhase, 2) + " in phase, " + juce::String (q->correlation(), 2) + " out of phase");
    }

    // 11. Init
    {
        auto p = make();
        for (const char* id : { "g1", "g3", "w2", "w5", "out" }) setParam (*p, id, 5.0f);
        for (const char* id : { "mu1", "so2", "ph4", "swap", "dim", "bypass" }) setParam (*p, id, 1.0f);
        setParam (*p, "monitor", 3.0f); setParam (*p, "xo2", 200.0f); setParam (*p, "slope", 2.0f);
        p->resetAllToDefaults();
        bool ok = true;
        for (auto* prm : p->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                ok = ok && std::abs (rp->getValue() - rp->getDefaultValue()) < 1.0e-4f;
        check (ok, "Init resets every parameter to its default");
    }

    // 12. stress: random parameters, odd block sizes, loud noise; the output has to stay finite
    {
        bool finite = true;
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u01 (0.0f, 1.0f), u (-1.0f, 1.0f);
        auto p = std::make_unique<SektorProcessor>();
        p->prepareToPlay (kSr, 480);
        juce::MidiBuffer midi;
        for (int round = 0; round < 120; ++round)
        {
            for (auto* prm : p->getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) rp->setValueNotifyingHost (u01 (rng));
            const int bs = 1 + (int) (u01 (rng) * 700.0f);
            juce::AudioBuffer<float> buf (2, bs);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < bs; ++i) buf.setSample (ch, i, 0.9f * u (rng));
            p->processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < bs; ++i) finite = finite && std::isfinite (buf.getSample (ch, i)) && std::abs (buf.getSample (ch, i)) < 200.0f;
        }
        check (finite, "random parameters and block sizes: output stays finite");
    }

    // 13. the editor builds and draws
    {
        auto p = make();
        run (*p, 24000, [] (long t) { return sine (t, 0.4f, 200.0); }, [] (long t) { return sine (t, 0.3f, 200.0); });
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setVisible (true);
        static_cast<SektorEditor*> (ed.get())->refreshForTest();
        check (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f).isValid(), "editor renders");
    }

    std::printf (fails == 0 ? "ALL OK\n" : "FAILURES: %d\n", fails);
    return fails == 0 ? 0 : 1;
}
