// Halden VT-4 — CLASSIC vs TWIN measurements (offline, same DSP as the plugin).
//   twin_meas            table of gain / THD / response / noise / HPF per path and mode
//   twin_meas dump F     writes a CLASSIC render of a fixed test signal to F (raw doubles)
#include "dsp/Device.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <random>
using namespace vt4;
static constexpr double FS = 176400.0;
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-300)); }

static std::complex<double> dft (const std::vector<double>& y, double f)
{
    const int n = (int) y.size(); double re = 0, im = 0, sw = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = 2 * kPi * i / (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        const double a = 2 * kPi * f * i / FS;
        re += w * y[(size_t) i] * std::cos (a); im -= w * y[(size_t) i] * std::sin (a); sw += w;
    }
    return { re * 2 / sw, im * 2 / sw };
}
struct T { double g, thd, h2, h3; };
static T tone (Device& d, double f, double a, double settle = 0.25, double meas = 0.2)
{
    const int ns = (int) (settle * FS), nm = (int) (meas * FS);
    std::vector<double> y ((size_t) nm); double l, r;
    for (int n = 0; n < ns + nm; ++n) { const double x = a * std::sin (2 * kPi * f * n / FS); d.process (x, x, l, r); if (n >= ns) y[(size_t) (n - ns)] = l; }
    double h[10] {}; for (int k = 1; k <= 9 && f * k < 0.45 * FS; ++k) h[k] = std::abs (dft (y, f * k));
    double s = 0; for (int k = 2; k <= 9; ++k) s += h[k] * h[k];
    return { db (h[1] / a), 100 * std::sqrt (s) / h[1], db (h[2] / h[1]), db (h[3] / h[1]) };
}
static DeviceParams base (int amp, int mode)
{
    DeviceParams p; p.amp = amp; p.mode = mode; p.noise = false; return p;
}
int main (int argc, char** argv)
{
    if (argc > 2 && std::strcmp (argv[1], "dump") == 0)
    {
        // CLASSIC, WARM, musical EQ, noise on: tones + pink-ish noise burst
        DeviceParams p; p.ch[0].hpfHz = 25.0;
        p.ch[0].band[kLow] = { 4.0, 50.0, false, 5.0 }; p.ch[0].band[kPres] = { 3.0, 3900.0, false, 0.0 }; p.ch[1] = p.ch[0];
        Device d; d.prepare (FS, p);
        std::mt19937 g (7); std::normal_distribution<double> nd (0, 0.1);
        FILE* f = std::fopen (argv[2], "wb"); double l, r;
        for (int n = 0; n < (int) (0.6 * FS); ++n)
        {
            const double x = 0.4 * std::sin (2 * kPi * 997 * n / FS) + 0.3 * std::sin (2 * kPi * 61 * n / FS) + nd (g);
            d.process (x, 0.8 * x, l, r); std::fwrite (&l, 8, 1, f); std::fwrite (&r, 8, 1, f);
        }
        std::fclose (f); return 0;
    }
    const char* mn[3] = { "CLEAN", "WARM", "BOLD" };
    for (int amp = 0; amp < 2; ++amp)
        for (int m = 0; m < 3; ++m)
        {
            Device d; d.prepare (FS, base (amp, m));
            const auto& k = d.core[0];
            std::printf ("%s %-5s  s1 Ip %.3f mA  s3 Ip %.3f mA  rA %.4f r3 %.4f pad %.4f\n", amp ? "TWIN   " : "CLASSIC", mn[m],
                         k.s1.sol.ip * 1e3, k.s3.sol.ip * 1e3, k.rA, k.r3, k.rPad);
            const double a18 = std::pow (10, -18 / 20.0);
            for (double lev : { -18.0, -6.0, 0.0 })
            {
                const T t = tone (d, 1000, std::pow (10, lev / 20));
                std::printf ("   1 kHz %+3.0f dBFS: gain %+.3f dB  THD %.4f %%  H2 %.0f  H3 %.0f\n", lev, t.g, t.thd, t.h2, t.h3);
            }
            const T t30 = tone (d, 30, a18, 0.5, 0.4);
            std::printf ("   30 Hz −18 dBFS: THD %.4f %% (H3 %.0f)\n", t30.thd, t30.h3);
            std::printf ("   response (−18 dBFS):");
            const double g1k = tone (d, 1000, a18).g;
            for (double f : { 20.0, 50.0, 10000.0, 20000.0, 30000.0 }) std::printf ("  %g Hz %+.2f", f, tone (d, f, a18, 0.3, f < 100 ? 0.3 : 0.1).g - g1k);
            std::printf ("\n");
        }
    // noise and HPF
    for (int amp = 0; amp < 2; ++amp)
    {
        DeviceParams p; p.amp = amp; p.noise = true;
        Device d; d.prepare (FS, p);
        double l, r, acc = 0; // A-ish: just 20 Hz–20 kHz via 1-pole limits
        double hp = 0, hpx = 0, lp = 0;
        const double ah = std::exp (-2 * kPi * 20 / FS), al = std::exp (-2 * kPi * 20000 / FS);
        for (int n = 0; n < (int) (0.5 * FS); ++n) d.process (0, 0, l, r);
        const int N = (int) (1.0 * FS);
        for (int n = 0; n < N; ++n) { d.process (0, 0, l, r); hp = ah * (hp + l - hpx); hpx = l; lp = al * lp + (1 - al) * hp; acc += lp * lp; }
        std::printf ("%s WARM noise %.1f dBFS (re full-scale sine, 20 Hz–20 kHz)\n", amp ? "TWIN   " : "CLASSIC", 10 * std::log10 (acc / N * 2));
        DeviceParams q = base (amp, 1); q.ch[0].hpfHz = q.ch[1].hpfHz = 50.0;
        Device h; h.prepare (FS, q);
        const double a = std::pow (10, -18 / 20.0);
        const double g2k = tone (h, 2000, a).g;
        std::printf ("   HPF 50 Hz:");
        for (double f : { 25.0, 50.0, 100.0 }) std::printf ("  %g Hz %+.2f", f, tone (h, f, a, 0.5, 0.4).g - g2k);
        std::printf ("\n");
    }
    return 0;
}
