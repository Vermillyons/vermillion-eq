#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include "Curves.h"

namespace ve
{
struct Settings
{
    float inputDb = 0, drive = 50, colour = 50, outputDb = 0;
    std::array<float, 4> gain {}, width { 2, 2, 2, 2 };
    std::array<int, 4> choice {};
    std::array<bool, 4> on { true, true, true, true };
    int lowCut = 0, highCut = 0, slope = 0, process = 0, listen = 0, oversampling = 1;
    bool preamp = true, bypass = false;
};

// Hands audio to the window without locks.
struct Tap
{
    juce::AbstractFifo fifo { 1 << 15 }; std::vector<float> a = std::vector<float> (1 << 15), b = std::vector<float> (1 << 15);
    void push (const float* x, const float* y, int n) { const auto s = fifo.write (n); s.forEach ([&, i = 0] (int k) mutable { if (i < n) { a[(size_t) k] = x[i]; b[(size_t) k] = y[i]; } ++i; }); }
};
struct Meters { std::atomic<float> inputDb { -100.0f }, outputDb { -100.0f }; Tap tap; };

/** Input > preamp > cut filters > four bands > output, on the chosen part of the stereo image. No allocation or locks after prepare(). */
class Engine
{
public:
    void prepare (double sampleRate, int maxBlock, int channels, const Settings& s)
    {
        rate = sampleRate; block = juce::jmax (1, maxBlock); chans = juce::jlimit (1, 2, channels);
        int maxLat = 0;
        for (size_t i = 0; i < 3; ++i)
        {
            os[i] = std::make_unique<juce::dsp::Oversampling<float>> (2, i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            os[i]->initProcessing ((size_t) block); maxLat = juce::jmax (maxLat, latencyFor ((int) i));
        }
        for (auto* b : { &work, &clean, &dry }) b->setSize (2, block);
        tapIn.assign ((size_t) block, 0); tapOut.assign ((size_t) block, 0);
        for (auto* d : { &dryDelay, &cleanDelay }) { d->setSize (2, maxLat + 1); d->clear(); }
        dryPos = cleanPos = 0; active = juce::jlimit (0, 2, s.oversampling); mode = chans == 2 ? juce::jlimit (0, 2, s.process) : 0; ramp = Ramp::none;
        configureRate(); snap (s); reset(); inMs = outMs = 0;
    }
    int latencyFor (int factor) const { return juce::roundToInt (os[(size_t) factor]->getLatencyInSamples()); }

    void process (juce::AudioBuffer<float>& buf, const Settings& s, Meters& m)
    {
        for (int pos = 0, n = buf.getNumSamples(); pos < n; pos += block) chunk (buf, pos, juce::jmin (block, n - pos), s, m);
    }

private:
    enum class Ramp { none, out, wait, in };
    struct Pre { double flux = 0, emph = 0, deem = 0, env = 0, dx = 0, dy = 0; };
    struct Chan { State low1, low2, high1, high2, lift, band[4], spanFall; Pre pre; };
    static double onePole (double seconds, double r) { return 1 - std::exp (-1 / (seconds * r)); }

    void configureRate()
    {
        const double r = rate * (1 << active);
        fluxC = onePole (1 / (2 * pi * 90), r); emphC = onePole (1 / (2 * pi * 2500), r); envC = onePole (0.02, r); dcR = 1 - 2 * pi * 4 / r; preC = onePole (0.015, r);
        smooth = onePole (0.015, rate); ctl = 1 - std::pow (1 - onePole (0.03, rate), (double) step);
    }
    void reset() { for (auto& c : ch) c = {}; for (auto& o : os) o->reset(); }

    // Values the filters glide between.
    static constexpr int nT = 21, step = 4;
    std::array<double, nT> targets (const Settings& s) const
    {
        std::array<double, nT> t {};
        for (size_t i = 0; i < 4; ++i)
        {
            const auto c = (size_t) s.choice[i];
            t[i] = s.on[i] ? s.gain[i] : 0; t[4 + i] = s.width[i];
            t[8 + i] = std::log (i == 2 ? spanLo[c] : bandHz ((int) i, s.choice[i]));
        }
        t[12] = std::log (spanHi[(size_t) s.choice[2]]);
        t[13] = s.preamp ? liftDb (s.colour * 0.01) : 0;
        t[14] = s.lowCut ? std::log (lowCutHz[(size_t) s.lowCut]) : cur[14]; t[15] = s.highCut ? std::log (highCutHz[(size_t) s.highCut]) : cur[15];
        t[16] = s.lowCut && ! s.slope; t[17] = s.lowCut && s.slope; t[18] = s.highCut && ! s.slope; t[19] = s.highCut && s.slope; t[20] = 0;
        return t;
    }
    void snap (const Settings& s)
    {
        cur[14] = std::log (25.0); cur[15] = std::log (20000.0); cur = targets (s); design();
        in = juce::Decibels::decibelsToGain (s.inputDb); out = juce::Decibels::decibelsToGain (s.outputDb); drv = driveGain (s); amt = amount (s); preMix = s.preamp; byp = s.bypass ? 0 : 1;
        for (int i = 0; i < 4; ++i) hear[(size_t) i] = i == s.listen;
    }
    void design()
    {
        for (size_t i : { 0u, 1u, 3u }) bands[i] = bell (rate, std::exp (cur[8 + i]), cur[i], cur[4 + i]);
        const auto sp = span (std::exp (cur[10]), std::exp (cur[12]), cur[2], cur[6]);
        bands[2] = shelf (rate, sp.lo, sp.g); fall = shelf (rate, sp.hi, -sp.g); lift = shelf (rate, liftHz, cur[13]);
        for (int o = 1; o < 3; ++o) { lowF[o - 1] = lowCut (rate, std::exp (cur[14]), o); highF[o - 1] = highCut (rate, std::exp (cur[15]), o); }
    }
    static double driveGain (const Settings& s) { return 0.25 * std::pow (16.0, s.drive * 0.01); }
    static double amount (const Settings& s) { const double c = s.colour * 0.01; return c * (2 - c); }

    // Rounded, never fully flat: close to how a transistor stage runs out of room.
    static double soft (double u) { return u / std::sqrt (1 + u * u); }

    double preamp (Pre& p, double x, double k, double c) const
    {
        // Transformer: the core fills up on low notes first, which adds harmonics to the bass only.
        p.flux += fluxC * (x - p.flux);
        const double x1 = x + soft (p.flux * k * 1.5) / (k * 1.5) - p.flux;
        // Highs are pushed a little into the stage and brought back after it.
        p.emph += emphC * (x1 - p.emph);
        const double e = x1 + tilt * (x1 - p.emph);
        // The working point moves with the level, so even harmonics grow as it is driven.
        p.env += envC * (std::abs (e) - p.env);
        const double b = 0.06 + 0.22 * juce::jmin (1.0, k * p.env), d = 1 + b * b;
        const double n = (soft (k * e + b) - soft (b)) * d * std::sqrt (d) / k;
        const double h = tilt * (1 - emphC), y = (n + h * p.deem) / (1 + h);
        p.deem += emphC * (y - p.deem);
        const double z = y - p.dx + dcR * p.dy; p.dx = y; p.dy = z;
        return x + c * (z - x);
    }

    void chunk (juce::AudioBuffer<float>& buf, int pos, int n, const Settings& s, Meters& m)
    {
        const int wantMode = chans == 2 ? juce::jlimit (0, 2, s.process) : 0, wantOs = juce::jlimit (0, 2, s.oversampling);
        if ((wantOs != active || wantMode != mode) && ramp == Ramp::none) { ramp = Ramp::out; rampPos = 0; }
        const int fadeLen = juce::jmax (8, juce::roundToInt (rate * 0.006)), waitLen = juce::roundToInt (rate * 0.03);
        const int lat = latencyFor (active), dn = dryDelay.getNumSamples(), used = chans == 2 && mode == 0 ? 2 : 1;
        float* x[2] { buf.getWritePointer (0, pos), chans == 2 ? buf.getWritePointer (1, pos) : nullptr };

        for (int c = 0; c < chans; ++c)
        {
            auto* q = dryDelay.getWritePointer (c); auto* d = dry.getWritePointer (c); int p = dryPos;
            for (int i = 0; i < n; ++i) { float v = x[c][i]; v = std::isfinite (v) ? juce::jlimit (-64.0f, 64.0f, v) : 0.0f; x[c][i] = v; q[p] = v; d[i] = q[(p + dn - lat) % dn]; if (++p == dn) p = 0; }
        }
        dryPos = (dryPos + n) % dn;

        // Pick the part to work on and apply input gain; the untouched copy waits for the preamp's delay.
        const double inT = juce::Decibels::decibelsToGain ((double) s.inputDb), outT = juce::Decibels::decibelsToGain ((double) s.outputDb);
        auto* w0 = work.getWritePointer (0); auto* w1 = work.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            in += smooth * (inT - in); const float g = (float) in;
            if (mode == 0) { w0[i] = x[0][i] * g; w1[i] = chans == 2 ? x[1][i] * g : 0.0f; }
            else { w0[i] = 0.5f * (x[0][i] + (mode == 1 ? x[1][i] : -x[1][i])) * g; w1[i] = 0; }
            for (int c = 0; c < 2; ++c) { auto* q = cleanDelay.getWritePointer (c); q[cleanPos] = work.getSample (c, i); clean.setSample (c, i, q[(cleanPos + dn - lat) % dn]); }
            if (++cleanPos == dn) cleanPos = 0;
        }

        juce::dsp::AudioBlock<float> wb (work.getArrayOfWritePointers(), 2, (size_t) n);
        auto up = os[(size_t) active]->processSamplesUp (wb);
        const double dT = driveGain (s), aT = amount (s);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            drv += preC * (dT - drv); amt += preC * (aT - amt);
            for (int c = 0; c < used; ++c) { auto* u = up.getChannelPointer ((size_t) c); u[i] = (float) preamp (ch[c].pre, u[i], drv, amt); }
        }
        os[(size_t) active]->processSamplesDown (wb);

        const auto t = targets (s);
        const double preT = s.preamp ? 1 : 0, bypT = s.bypass ? 0 : 1, vu = onePole (0.12, rate);
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            if (tick == 0) { bool moving = false; for (size_t k = 0; k < nT; ++k) { const double d = t[k] - cur[k]; if (d != 0) { cur[k] = std::abs (d) < 1.0e-5 ? t[k] : cur[k] + ctl * d; moving = true; } } if (moving) design(); }
            tick = (tick + 1) % step;
            preMix += smooth * (preT - preMix); out += smooth * (outT - out); byp += smooth * (bypT - byp);
            for (size_t k = 0; k < 4; ++k) hear[k] += smooth * ((s.listen == (int) k ? 1.0 : 0.0) - hear[k]);

            double y[2] {};
            for (int c = 0; c < used; ++c)
            {
                auto& k = ch[c]; const double cl = clean.getSample (c, i);
                double v = cl + preMix * (work.getSample (c, i) - cl);
                v = k.lift.run (lift, v);
                v += cur[16] * (k.low1.run (lowF[0], v) - v) + cur[17] * (k.low2.run (lowF[1], v) - v);
                v += cur[18] * (k.high1.run (highF[0], v) - v) + cur[19] * (k.high2.run (highF[1], v) - v);
                for (int b = 0; b < 4; ++b) v = k.band[b].run (bands[(size_t) b], v);
                y[c] = k.spanFall.run (fall, v) * out;
            }
            const double d0 = dry.getSample (0, i), d1 = chans == 2 ? dry.getSample (1, i) : d0;
            if (chans == 1) y[1] = y[0];
            else if (mode == 1) { const double M = y[0], S = 0.5 * (d0 - d1); y[0] = M + S; y[1] = M - S; }
            else if (mode == 2) { const double S = y[0], M = 0.5 * (d0 + d1); y[0] = M + S; y[1] = M - S; }
            if (! std::isfinite (y[0]) || ! std::isfinite (y[1])) { y[0] = y[1] = 0; bad = true; }
            y[0] = d0 + byp * (y[0] - d0); y[1] = d1 + byp * (y[1] - d1);
            tapIn[(size_t) i] = (float) (0.5 * (d0 + d1)); tapOut[(size_t) i] = (float) (0.5 * (y[0] + y[1]));

            double fade = 1;
            if (ramp == Ramp::out)  fade = 1 - (double) juce::jmin (++rampPos, fadeLen) / fadeLen;
            if (ramp == Ramp::wait) { fade = 0; if (++rampPos >= waitLen) { ramp = Ramp::in; rampPos = 0; } }
            else if (ramp == Ramp::in) { fade = (double) ++rampPos / fadeLen; if (rampPos >= fadeLen) ramp = Ramp::none; }
            fade = fade * fade * (3 - 2 * fade);
            const double M = 0.5 * (y[0] + y[1]), S = 0.5 * (y[0] - y[1]), dv[2] { d0, d1 }, g0 = byp * in + 1 - byp;
            inMs += vu * (juce::jmax (d0 * d0, d1 * d1) * g0 * g0 - inMs); outMs += vu * (juce::jmax (y[0] * y[0], y[1] * y[1]) - outMs);
            for (int c = 0; c < chans; ++c) x[c][i] = (float) (fade * (chans == 1 ? (1 - hear[3]) * y[0] + hear[3] * (y[0] - d0) : hear[0] * y[c] + hear[1] * M + hear[2] * S + hear[3] * (y[c] - dv[c])));
        }
        if (bad) { reset(); inMs = outMs = 0; }
        if (ramp == Ramp::out && rampPos >= fadeLen) { active = wantOs; mode = wantMode; configureRate(); reset(); cleanDelay.clear(); ramp = Ramp::wait; rampPos = 0; }
        m.tap.push (tapIn.data(), tapOut.data(), n);
        m.inputDb.store ((float) db (inMs), std::memory_order_relaxed); m.outputDb.store ((float) db (outMs), std::memory_order_relaxed);
    }

    double rate = 48000; int block = 512, chans = 2, active = 1, mode = 0, dryPos = 0, cleanPos = 0, rampPos = 0, tick = 0; Ramp ramp = Ramp::none;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> os;
    juce::AudioBuffer<float> work, clean, dry, dryDelay, cleanDelay; std::vector<float> tapIn, tapOut;
    Chan ch[2]; Biquad bands[4], fall, lift, lowF[2], highF[2];
    std::array<double, nT> cur {}; std::array<double, 4> hear { 1, 0, 0, 0 };
    static constexpr double tilt = 0.5;
    double fluxC = 0, emphC = 0, envC = 0, dcR = 1, preC = 0, smooth = 0, ctl = 0, in = 1, out = 1, drv = 1, amt = 0.75, preMix = 1, byp = 1, inMs = 0, outMs = 0;
};
} // namespace ve
