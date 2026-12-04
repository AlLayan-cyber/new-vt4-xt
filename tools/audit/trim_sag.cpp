#include "dsp/Device.h"
#include <cstdio>
using namespace vt4;
int main(){ const double fs=176400; double l,r; DeviceParams p; p.mode=kBold; p.driveDb=12; Device d; d.prepare(fs,p);
 for(long i=0;i<(long)(fs*1);++i) d.process(0,0,l,r);
 const double t0=d.core[0].trim, b0=d.bplus();
 double tmin=t0,tmax=t0,bmin=b0;
 for(long i=0;i<(long)(fs*4);++i){ const double x=0.9*std::sin(2*kPi*60.0*i/fs); d.process(x,x,l,r); tmin=std::min(tmin,d.core[0].trim); tmax=std::max(tmax,d.core[0].trim); bmin=std::min(bmin,d.bplus()); }
 std::printf("idle trim %.6f, under 0.9 FS 60 Hz (BOLD +12): trim range %.6f..%.6f (%+.3f dB), B+ idle %.2f V min %.2f V (sag %.2f V)\n",t0,tmin,tmax,20*std::log10(tmax/tmin),b0,bmin,b0-bmin); }
