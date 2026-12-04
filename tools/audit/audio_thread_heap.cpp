#include "dsp/Engine.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace vt4;
static thread_local bool tCount = false;
static std::atomic<long> gFree { 0 }, gNew { 0 };
void* operator new (std::size_t n) { if (tCount) gNew++; return std::malloc (n ? n : 1); }
void operator delete (void* p) noexcept { if (tCount && p) gFree++; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (tCount && p) gFree++; std::free (p); }
int main()
{
    const double fs = 176400.0;
    DeltaEngine e; DeviceParams p; e.prepare (fs, p, true);
    double l, r; long blocks = 0;
    // "audio thread": 64-sample host blocks at real-time pace, serial changing every 20 ms
    auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < 14000; ++b)            // ~2 s of audio at 44.1k / 64
    {
        if (b % 160 == 0) { p.serial = 1 + (b / 14) % 999; }
        tCount = true;
        e.setParams (p);
        e.poll();
        for (int i = 0; i < 256; ++i) e.process (0.1, 0.1, l, r);
        tCount = false;
        ++blocks;
        std::this_thread::sleep_until (t0 + std::chrono::microseconds ((long) ((b + 1) * 64.0 / 44100.0 * 1e6)));
    }
    std::printf ("blocks %ld: operator new on audio thread %ld, operator delete on audio thread %ld\n", blocks, gNew.load(), gFree.load());
}
