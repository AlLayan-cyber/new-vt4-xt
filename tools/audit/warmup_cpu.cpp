#include "dsp/Device.h"
#include <chrono>
#include <cstdio>
using namespace vt4; using clk = std::chrono::steady_clock;
int main(){ const double fs=176400; double l,r;
 for (int wu=0; wu<2; ++wu){ DeviceParams p; p.warmup=wu; Device d; d.prepare(fs,p);
  auto a=clk::now(); for(long i=0;i<(long)(fs*3);++i) d.process(0.1*std::sin(i*0.03),0.1*std::sin(i*0.03),l,r);
  double s=std::chrono::duration<double>(clk::now()-a).count();
  std::printf("warmup=%d: 3 s of audio computed in %.3f s (%.1f %% of real time per instance at 4x)\n",wu,s,100*s/3); } }
