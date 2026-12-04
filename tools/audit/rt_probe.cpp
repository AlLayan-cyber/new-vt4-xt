// Stage 0 audit probe — measures, changes nothing.
// Build: g++ -O2 -std=c++17 -ISource tools/audit/rt_probe.cpp -o rt_probe -lpthread
// It times the operations that the audit found reachable from the audio
// thread, counts heap allocations inside them, and evaluates the triode
// models at datasheet operating points.
#include "dsp/Engine.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>
#include <algorithm>

using namespace vt4;
static std::atomic<long> gAllocs { 0 };
static bool gCount = false;
void* operator new (std::size_t n) { if (gCount) gAllocs.fetch_add (1); if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using clk = std::chrono::steady_clock;
static double us (clk::time_point a, clk::time_point b) { return std::chrono::duration<double, std::micro> (b - a).count(); }

struct Stat { std::vector<double> v; Stat() { v.reserve (8192); } void add (double x) { v.push_back (x); }
    void print (const char* name, double budgetUs = 0.0) {
        std::sort (v.begin(), v.end()); auto q = [&] (double p) { return v[(size_t) std::min ((double) v.size() - 1, p * (double) v.size())]; };
        double s = 0; for (double x : v) s += x;
        std::printf ("%-46s n=%6zu mean %9.2f  p50 %9.2f  p99 %9.2f  p99.9 %9.2f  max %9.2f us", name, v.size(), s / (double) v.size(), q (0.5), q (0.99), q (0.999), v.back());
        if (budgetUs > 0) std::printf ("  (budget %.0f us)", budgetUs);
        std::printf ("\n"); } };

static void tubes()
{
    std::printf ("\n== Triode model at datasheet points ==\n");
    struct Pt { const char* name; TriodeParams t; double va, vg, ia, gm, rp, mu; } pts[] = {
        { "5751 @ 250 V / -3.0 V", TriodeParams::t5751(), 250.0, -3.0, 1.0e-3, 1.2e-3, 58.0e3, 70.0 },
        { "5751 @ 100 V / -1.0 V", TriodeParams::t5751(), 100.0, -1.0, 0.8e-3, 1.2e-3, 58.0e3, 70.0 },
        { "6922 @  90 V / -1.3 V", TriodeParams::t6922(),  90.0, -1.3, 15.0e-3, 12.5e-3, 2.6e3, 33.0 },
    };
    for (auto& p : pts)
    {
        const TriodeEval e = triode (p.t, p.vg, p.va);
        const double gm = e.dIpdVg, rp = 1.0 / e.dIpdVp, mu = gm * rp;
        std::printf ("%-22s Ia %7.3f mA (ds %6.3f, %+6.1f %%)  gm %6.3f mA/V (ds %6.3f, %+6.1f %%)  rp %7.2f k (ds %6.2f, %+6.1f %%)  mu %6.1f (ds %5.1f, %+6.1f %%)\n",
            p.name, e.ip * 1e3, p.ia * 1e3, 100 * (e.ip / p.ia - 1), gm * 1e3, p.gm * 1e3, 100 * (gm / p.gm - 1),
            rp * 1e-3, p.rp * 1e-3, 100 * (rp / p.rp - 1), mu, p.mu, 100 * (mu / p.mu - 1));
    }
}

int main()
{
    std::printf ("sizeof(Device) %zu B, sizeof(Circuit) %zu B, sizeof(CircuitWorkspace) %zu B, sizeof(Transformer) %zu B\n",
                 sizeof (Device), sizeof (Circuit), sizeof (CircuitWorkspace), sizeof (Transformer));
    tubes();
    const double fs = 176400.0;   // 44.1 kHz x4
    DeviceParams p;
    auto t0 = clk::now();
    Device d; d.prepare (fs, p);
    std::printf ("\nDevice::prepare (background build) %.1f ms\n", us (t0, clk::now()) / 1000.0);

    // steady processing, static knobs
    Stat stStatic, stKnob, stRect, stMode, stIron, stCopy, stJump, stTick;
    double l, r;
    for (int i = 0; i < 2000; ++i) d.process (0.1, 0.1, l, r);
    const int blk = 64 * 4;            // 64 host samples at 4x
    auto runBlock = [&] (Stat& s, double amp, int phase0) {
        auto a = clk::now();
        for (int i = 0; i < blk; ++i) { const double x = amp * std::sin (2 * kPi * 1000.0 * (phase0 + i) / fs); d.process (x, x, l, r); }
        s.add (us (a, clk::now())); };
    for (int b = 0; b < 3000; ++b) runBlock (stStatic, 0.25, b * blk);

    // one knob sweeping continuously (EQ rebuild path inside controlTick)
    gCount = true; gAllocs = 0;
    for (int b = 0; b < 3000; ++b)
    {
        p.ch[0].band[kBody].gainDb = 6.0 * std::sin (b * 0.01);
        p.ch[0].band[kPres].freq = 1200.0 * std::pow (2.0, 2.7 * (0.5 + 0.5 * std::sin (b * 0.013)));
        p.ch[0].hpfHz = 18.0 + 40.0 * (0.5 + 0.5 * std::sin (b * 0.007));
        d.setParams (p);
        runBlock (stKnob, 0.25, b * blk);
    }
    const long allocKnob = gAllocs.load();
    // mode / rectifier toggles (supply rebuild + stage rebuild + noise reseed)
    gAllocs = 0;
    for (int b = 0; b < 200; ++b)
    {
        p.mode = b % 3; auto a = clk::now(); d.setParams (p); stMode.add (us (a, clk::now())); runBlock (stRect, 0.25, b * blk);
    }
    for (int b = 0; b < 200; ++b)
    {
        p.iron = 1 + (b & 1); auto a = clk::now(); d.setParams (p); stIron.add (us (a, clk::now())); runBlock (stRect, 0.25, b * blk);
    }
    const long allocToggle = gAllocs.load();
    // DELTA engage copies a whole device; restartAtRest = jumpToTargets
    Device alt;
    gAllocs = 0;
    for (int i = 0; i < 200; ++i) { auto a = clk::now(); alt = d; stCopy.add (us (a, clk::now())); }
    for (int i = 0; i < 50; ++i) { auto a = clk::now(); d.jumpToTargets(); stJump.add (us (a, clk::now())); }
    const long allocCopy = gAllocs.load();
    gCount = false;

    std::printf ("\n== Device at 176.4 kHz, block = 64 host samples (256 at 4x); real-time budget %.0f us ==\n", 64.0 / 44100.0 * 1e6);
    stStatic.print ("block, knobs still", 64.0 / 44100.0 * 1e6);
    stKnob.print ("block, 3 knobs moving (EQ/HPF rebuilds)", 64.0 / 44100.0 * 1e6);
    stRect.print ("block after MODE/IRON change", 64.0 / 44100.0 * 1e6);
    stMode.print ("Device::setParams(MODE cycle: PSU+noise)");
    stIron.print ("Device::setParams(IRON toggle)");
    stCopy.print ("Device copy (DELTA engage: *alt = *main)");
    stJump.print ("Device::jumpToTargets (restartAtRest)");
    std::printf ("heap allocations: knob sweep %ld, mode/iron toggles %ld, copy+jump %ld\n", allocKnob, allocToggle, allocCopy);

    // SOLO warm-up on the audio thread
    for (double hs : { 48000.0, 96000.0, 192000.0 })
    {
        SoloEngine s; s.prepare (hs);
        std::vector<float> L (512, 0.1f), R (512, 0.1f);
        s.process (L.data(), R.data(), 512);
        SoloWindow w; w.type = 0; w.f1 = 200; w.f2 = 2000;
        auto a = clk::now();
        s.setRequest (true, 0, 2, kLink, w);
        std::printf ("SoloEngine::setRequest (new window, warms on 0.5 s) at %6.0f Hz: %8.1f us (block 64 = %.0f us)\n", hs, us (a, clk::now()), 64.0 / hs * 1e6);
    }

    // triode robust fallback cost
    {
        TubeStage st; InputStageValues v; buildInputStage (st.c, v); CircuitWorkspace ws; st.c.compile (fs, ws);
        st.settle (3.0, 285.0, ws);
        double p2[2]; st.c.controls (st.u, p2);
        const double F00 = st.c.feedback (0, 0), F01 = st.c.feedback (0, 1), F10 = st.c.feedback (1, 0), F11 = st.c.feedback (1, 1);
        Stat sr;
        for (int i = 0; i < 2000; ++i) { double pp[2] { p2[0] + 0.01 * (i % 50), p2[1] }; auto a = clk::now(); st.sol.solveRobust (st.tube, pp, F00, F01, F10, F11); sr.add (us (a, clk::now())); }
        sr.print ("TriodeSolver::solveRobust (one call)");
        // how often does the plain Newton fail under overload?
        Device od; DeviceParams q; q.mode = kBold; q.driveDb = 12.0; od.prepare (fs, q); od.jumpToTargets();
        Stat ob;
        for (int b = 0; b < 2000; ++b) { auto a = clk::now(); for (int i = 0; i < blk; ++i) { const double x = 1.0 * std::sin (2 * kPi * 50.0 * (b * blk + i) / fs) + ((b * blk + i) % 1000 == 0 ? 1.0 : 0.0); od.process (x, x, l, r); } ob.add (us (a, clk::now())); }
        int rc = 0; for (auto& k : od.core) rc += k.s1.sol.robustCalls + k.s2.sol.robustCalls + k.s3.sol.robustCalls;
        ob.print ("block, BOLD +12 dB drive, 0 dBFS 50 Hz + spikes", 64.0 / 44100.0 * 1e6);
        std::printf ("robust fallbacks during that run: %d (of %d tube-samples)\n", rc, 2000 * blk * 6);
    }
    return 0;
}
