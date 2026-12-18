#pragma once
#include <cmath>
#include <complex>
#include <array>

// Filtros SVF (state variable, trapezoidal / Simper). Estaveis com automacao
// rapida, sem "zipper", sem ruido numerico em graves baixos (ao contrario de biquads
// diretos em float).
namespace mneq
{
constexpr double kPi = 3.14159265358979323846;

enum class Type { Bell, LowShelf, HighShelf, HighPass, LowPass };

struct Coeffs
{
    double a1 = 1, a2 = 0, a3 = 0;
    double m0 = 1, m1 = 0, m2 = 0;
    double g = 0, k = 1; // guardados para calcular a curva

    static Coeffs make (Type t, double freq, double q, double gainDb, double sampleRate)
    {
        Coeffs c;
        const double nyq = sampleRate * 0.5;
        freq = std::fmin (freq, nyq * 0.995);
        double g = std::tan (kPi * freq / sampleRate);
        double k = 1.0 / q;
        const double A = std::pow (10.0, gainDb / 40.0);

        switch (t)
        {
            case Type::Bell:
                k = 1.0 / (q * A);
                c.m0 = 1; c.m1 = k * (A * A - 1.0); c.m2 = 0; break;
            case Type::LowShelf:
                g /= std::sqrt (A);
                c.m0 = 1; c.m1 = k * (A - 1.0); c.m2 = A * A - 1.0; break;
            case Type::HighShelf:
                g *= std::sqrt (A);
                c.m0 = A * A; c.m1 = k * (1.0 - A) * A; c.m2 = 1.0 - A * A; break;
            case Type::HighPass:
                c.m0 = 1; c.m1 = -k; c.m2 = -1; break;
            case Type::LowPass:
                c.m0 = 0; c.m1 = 0; c.m2 = 1; break;
        }
        c.g = g; c.k = k;
        c.a1 = 1.0 / (1.0 + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    // Resposta exata do filtro digital na frequencia f (transformada bilinear)
    std::complex<double> response (double f, double sampleRate) const
    {
        const double wf = std::tan (kPi * std::fmin (f, sampleRate * 0.4999) / sampleRate);
        const std::complex<double> w (0.0, wf / g);
        const auto den = w * w + k * w + 1.0;
        return m0 + (m1 * w + m2) / den;
    }
};

struct Svf
{
    double ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }

    inline double process (double v0, const Coeffs& c)
    {
        const double v3 = v0 - ic2;
        const double v1 = c.a1 * ic1 + c.a2 * v3;
        const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }
};

// Q de cada estagio Butterworth para 12/24/36/48 dB/oct
inline const double* butterQs (int slopeIndex, int& numStages)
{
    static const double q12[] = { 0.70710678 };
    static const double q24[] = { 0.54119610, 1.30656296 };
    static const double q36[] = { 0.51763809, 0.70710678, 1.93185165 };
    static const double q48[] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
    switch (slopeIndex)
    {
        case 0:  numStages = 1; return q12;
        case 1:  numStages = 2; return q24;
        case 2:  numStages = 3; return q36;
        default: numStages = 4; return q48;
    }
}
} // namespace mneq
