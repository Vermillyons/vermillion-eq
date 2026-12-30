#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Curves.h"
#include "Engine.h"

namespace ve
{
/** Turns the audio passing through into two spectra for the graph, and listens for Match. Runs on the message thread. */
class Analyser
{
public:
    static constexpr int points = 180, bandsN = 28;
    static constexpr double loHz = 14, hiHz = 42000;
    static double pointHz (int i) { return loHz * std::pow (hiHz / loHz, i / (points - 1.0)); }
    static double bandHz (int i) { return 31.5 * std::pow (2.0, i / 3.0); }
    std::array<float, points> before {}, after {};

    void prepare (double r) { rate = r; before.fill (-100); after.fill (-100); hist[0].assign (size, 0); hist[1].assign (size, 0); }
    void startMatch() { sum.fill (0); frames = 0; matching = true; }
    void stopMatch() { matching = false; }
    bool isMatching() const { return matching; }
    double progress() const { return juce::jlimit (0.0, 1.0, frames / (double) needed); }
    bool heardEnough() const { return frames >= needed; }
    std::array<double, bandsN> heard() const { std::array<double, bandsN> d; for (size_t i = 0; i < bandsN; ++i) d[i] = db (sum[i] / juce::jmax (1, frames)); return d; }

    // Returns true when a new picture is ready.
    bool update (Tap& tap)
    {
        const int n = tap.fifo.getNumReady(); if (n == 0 || hist[0].empty()) return false;
        const auto s = tap.fifo.read (n);
        s.forEach ([&] (int k) { hist[0][(size_t) head] = tap.a[(size_t) k]; hist[1][(size_t) head] = tap.b[(size_t) k]; head = (head + 1) % size; ++fresh; });
        if (fresh < size / 4) return false;
        fresh = 0; run (0, before); run (1, after); return true;
    }

private:
    static constexpr int order = 13, size = 1 << order;
    void run (int which, std::array<float, points>& view)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        double e = 0; for (int i = 0; i < size; ++i) { const float v = hist[which][(size_t) ((head + i) % size)]; buf[(size_t) i] = v; e += v * v; }
        window.multiplyWithWindowingTable (buf.data(), (size_t) size); fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        const double hz = rate / size, norm = 16.0 / ((double) size * size); // a full-scale sine reads 0 dB
        auto power = [&] (double a, double b) { const int i0 = juce::jlimit (1, size / 2, (int) std::floor (a / hz + 0.5)), i1 = juce::jlimit (i0, size / 2, (int) std::floor (b / hz + 0.5)); double p = 0; for (int i = i0; i <= i1; ++i) p += (double) buf[(size_t) i] * buf[(size_t) i]; return p * norm; };
        const double half = std::pow (hiHz / loHz, 0.5 / (points - 1));
        for (int i = 0; i < points; ++i)
        {
            const double f = pointHz (i), v = f > rate * 0.49 ? -100 : db (power (f / half, f * half));
            auto& o = view[(size_t) i]; o += (float) ((v > o ? 0.55 : 0.12) * (v - o));
        }
        if (which == 0 && matching && db (e / size) > -55 && frames < needed)
        { for (int i = 0; i < bandsN; ++i) sum[(size_t) i] += bandHz (i) * 1.12 < rate * 0.5 ? power (bandHz (i) / 1.1225, bandHz (i) * 1.1225) : 0; ++frames; }
    }
    double rate = 48000; int head = 0, fresh = 0, frames = 0; bool matching = false; static constexpr int needed = 100;
    std::vector<float> hist[2]; std::array<float, 2 * size> buf {}; std::array<double, bandsN> sum {};
    juce::dsp::FFT fft { order }; juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann, false };
};

struct Matched { std::array<int, 4> choice {}; std::array<double, 4> gain {}; };
/** Picks the four bands that bring a sound closest to an even balance, gently. Ranges with nothing in them are left alone. */
inline Matched matchBands (const std::array<double, Analyser::bandsN>& level)
{
    constexpr int N = Analyser::bandsN; std::array<double, N> want {}, weight {}; double top = -200, sw = 0, mean = 0;
    for (double l : level) top = std::max (top, l);
    for (int i = 0; i < N; ++i)
    {
        const double f = Analyser::bandHz (i), l = level[(size_t) i];
        const double target = f < 60 ? -3 * std::log2 (60 / f) : -1.5 * std::max (0.0, std::log2 (f / 120));
        weight[(size_t) i] = std::clamp ((l - (top - 42)) / 12, 0.0, 1.0) * (f < 45 ? 0.5 : 1);
        want[(size_t) i] = target - l; sw += weight[(size_t) i]; mean += weight[(size_t) i] * want[(size_t) i];
    }
    Matched best; if (sw < 3) return best;
    mean /= sw; double bestErr = 1.0e30;
    for (int combo = 0; combo < 54; ++combo)
    {
        const std::array<int, 4> c { combo % 3, combo / 3 % 2, combo / 6 % 3, combo / 18 };
        std::array<std::array<double, N>, 4> shape; double M[4][5] {};
        for (size_t b = 0; b < 4; ++b) { const auto sp = span (spanLo[(size_t) c[2]], spanHi[(size_t) c[2]], 4, 2); for (int i = 0; i < N; ++i) { const double f = Analyser::bandHz (i); shape[b][(size_t) i] = (b == 2 ? spanDb (f, sp) : db (bellPower (f / bandHz ((int) b, c[b]), 4, 2))) / 4; } }
        for (size_t a = 0; a < 4; ++a) { for (size_t b = 0; b < 4; ++b) for (size_t i = 0; i < N; ++i) M[a][b] += weight[i] * shape[a][i] * shape[b][i]; M[a][a] += 0.06 * sw; for (size_t i = 0; i < N; ++i) M[a][4] += weight[i] * shape[a][i] * (want[i] - mean); }
        for (int p = 0; p < 4; ++p) for (int r = 0; r < 4; ++r) if (r != p) { const double k = M[r][p] / M[p][p]; for (int q = p; q < 5; ++q) M[r][q] -= k * M[p][q]; }
        std::array<double, 4> g; double err = 0; for (int p = 0; p < 4; ++p) g[(size_t) p] = std::clamp (0.7 * M[p][4] / M[p][p], -5.0, 5.0);
        for (size_t i = 0; i < N; ++i) { double e = want[i] - mean; for (size_t b = 0; b < 4; ++b) e -= g[b] * shape[b][i]; err += weight[i] * e * e; }
        for (double v : g) err += 0.06 * sw * v * v;
        if (err < bestErr) { bestErr = err; best.choice = c; best.gain = g; }
    }
    for (auto& g : best.gain) g = std::round (g * 10) / 10;
    return best;
}
} // namespace ve
