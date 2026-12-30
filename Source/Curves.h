#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Every EQ shape, as plain maths. The sound engine, the graph and Match all use these, so what you see is what you hear.
namespace ve
{
constexpr double pi = 3.14159265358979323846;
inline double db (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-30)); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double magDb (double w) const
    {
        const double c = std::cos (w), s = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c + b2 * c2, ni = b1 * s + b2 * s2, dr = 1 + a1 * c + a2 * c2, di = a1 * s + a2 * s2;
        return db ((nr * nr + ni * ni) / (dr * dr + di * di));
    }
    Biquad inverse() const { return { 1 / b0, a1 / b0, a2 / b0, b1 / b0, b2 / b0 }; }
};
struct State { double z1 = 0, z2 = 0; double run (const Biquad& c, double x) { const double y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; } };

// Analogue shapes (power gain).
inline double bellPower (double x, double gainDb, double octaves)
{
    const double A = std::pow (10.0, gainDb / 40), n = std::pow (2.0, octaves), Q = std::sqrt (n) / (n - 1), r = (1 - x * x) * (1 - x * x);
    return (r + (x * A / Q) * (x * A / Q)) / (r + (x / (A * Q)) * (x / (A * Q)));
}
inline double shelfPower (double x, double gainDb) { const double g = std::pow (10.0, gainDb / 20); return (1 + x * x * g) / (1 + x * x / g); }
inline double cutPower (double x, int order) { return 1 / (1 + std::pow (x, 2 * order)); } // x = f/fc for a high cut, fc/f for a low cut

// Digital version of a shape: exact at zero, at the top of the band and at one point between.
template <typename Shape> Biquad matchAt (double wp, double w1, double zeta, Shape&& power)
{
    const double a2 = std::exp (-2 * zeta * wp), a1 = -2 * std::exp (-zeta * wp) * (zeta < 1 ? std::cos (std::sqrt (1 - zeta * zeta) * wp) : std::cosh (std::sqrt (zeta * zeta - 1) * wp));
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2;
    const double s = std::sin (w1 / 2), p1 = s * s, p0 = 1 - p1, p2 = 4 * p0 * p1;
    const double B0 = A0 * power (0.0), B1 = A1 * power (pi), B2 = (power (w1) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
    const double W = 0.5 * (std::sqrt (B0) + std::sqrt (B1)), b0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2)));
    return { b0, 0.5 * (std::sqrt (B0) - std::sqrt (B1)), -B2 / (4 * b0), a1, a2 };
}
template <typename Shape> Biquad match (double w0, double zeta, Shape&& power) { return matchAt (std::min (w0, 0.9 * pi), std::min (w0, 0.6 * pi), zeta, power); }
inline Biquad bell (double fs, double f0, double gainDb, double octaves)
{
    if (std::abs (gainDb) < 1.0e-4) return {};
    const double g = std::abs (gainDb), w0 = 2 * pi * f0 / fs, n = std::pow (2.0, octaves), Q = std::sqrt (n) / (n - 1);
    const auto up = match (w0, 1 / (2 * std::pow (10.0, g / 40) * Q), [&] (double w) { return bellPower (w / w0, g, octaves); });
    return gainDb > 0 ? up : up.inverse();
}
// One-pole version of a shape: exact at zero, at the top of the band and at one point between.
template <typename Shape> Biquad matchOne (double w0, Shape&& power)
{
    const double w1 = std::min (w0, 0.6 * pi), s = std::sin (w1 / 2), p1 = s * s, p0 = 1 - p1, T = power (w1), G = power (pi);
    const double r = std::sqrt (p0 * (T - 1) / (p1 * (G - T))), p = (r - 1) / (r + 1), n0 = 1 - p, n1 = (1 + p) * std::sqrt (G);
    return { 0.5 * (n0 + n1), 0.5 * (n0 - n1), 0, -p, 0 };
}
inline Biquad shelf (double fs, double f0, double gainDb)
{
    if (std::abs (gainDb) < 1.0e-4) return {};
    const double g = std::abs (gainDb), w0 = 2 * pi * f0 / fs;
    const auto up = matchOne (w0, [&] (double w) { return shelfPower (w / w0, g); });
    return gainDb > 0 ? up : up.inverse();
}
inline Biquad highCut (double fs, double fc, int order)
{
    const double w0 = 2 * pi * fc / fs;
    if (order == 1) return matchOne (w0, [&] (double w) { return cutPower (w / w0, 1); });
    const auto shape = [&] (double w) { return cutPower (w / w0, 2); };
    // Close to the top of the band, these poles follow the analogue slope best (found by search, within about 0.4 dB).
    return w0 > 0.6 * pi ? matchAt (1.06 * pi, 0.8 * std::min (w0, pi), 0.4, shape) : match (w0, std::sqrt (0.5), shape);
}
inline Biquad lowCut (double fs, double fc, int order)
{
    const double t = std::tan (pi * fc / fs);
    if (order == 1) return { 1 / (1 + t), -1 / (1 + t), 0, (t - 1) / (1 + t), 0 };
    const double n = 1 / (1 + std::sqrt (2.0) * t + t * t); return { n, -2 * n, n, 2 * (t * t - 1) * n, (1 - std::sqrt (2.0) * t + t * t) * n };
}

// The band choices.
constexpr std::array<double, 3> lowHz { 20, 40, 60 }, highHz { 15000, 20000, 50000 }, spanLo { 440, 620, 870 }, spanHi { 12000, 8000, 6400 };
constexpr std::array<double, 2> lowMidHz { 80, 120 };
constexpr std::array<double, 4> lowCutHz { 0, 25, 33, 40 }, highCutHz { 0, 24000, 20000, 17000 };
constexpr double liftHz = 5000;
inline double bandHz (int band, int choice) { return band == 0 ? lowHz[(size_t) choice] : band == 1 ? lowMidHz[(size_t) choice] : band == 3 ? highHz[(size_t) choice] : std::sqrt (spanLo[(size_t) choice] * spanHi[(size_t) choice]); }
// Preamp lift: the 2 dB measured on the reference sits at the middle of the Colour knob.
inline double liftDb (double colour) { return colour <= 0.5 ? 4 * colour : 2 + 2 * (colour - 0.5); }

// The wide high-mid band is a rise at one frequency and a matching fall at another. This finds the shelf size that makes the middle reach the dialled gain.
struct Span { double lo, hi, g; };
inline Span span (double lo, double hi, double gainDb, double octaves)
{
    const double k = std::pow (2.0, (octaves - 2) * 0.8); lo /= k; hi *= k;
    const double x1 = std::sqrt (hi / lo), x2 = 1 / x1; double g = gainDb;
    if (std::abs (gainDb) > 1.0e-4) for (int i = 0; i < 6; ++i) { const double c = db (shelfPower (x1, g)) - db (shelfPower (x2, g)); g = std::clamp (g * gainDb / c, -30.0, 30.0); }
    return { lo, hi, g };
}
inline double spanDb (double f, const Span& s) { return db (shelfPower (f / s.lo, s.g)) - db (shelfPower (f / s.hi, s.g)); }
} // namespace ve
