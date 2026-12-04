#include "dsp/Device.h"
#include <cstdio>
using namespace vt4;
int main(){ const double fs=176400; double l,r;
 for (int mode=0; mode<3; ++mode){ DeviceParams p; p.mode=mode; Device d; d.prepare(fs,p);
  double mn=1e9,mx=-1e9, bmn=1e9,bmx=-1e9;
  for(long i=0;i<(long)(fs*6);++i){ d.process(0.0,0.0,l,r); if(i>fs){ mn=std::min(mn,d.core[0].trim); mx=std::max(mx,d.core[0].trim); bmn=std::min(bmn,d.bplus()); bmx=std::max(bmx,d.bplus()); } }
  std::printf("mode %d: trim min %.9f max %.9f -> wobble %.2e dB; B+ ripple p-p %.3f V\n",mode,mn,mx,20*std::log10(mx/mn),bmx-bmn); } }
