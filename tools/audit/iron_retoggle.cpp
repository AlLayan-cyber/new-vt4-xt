#include "dsp/Device.h"
#include <cstdio>
using namespace vt4;
double run(int gap){ const double fs=176400; double l,r; DeviceParams p; Device d; d.prepare(fs,p);
 double prev=0,prev2=0,worst=0; long n=0;
 auto step=[&](){ const double x=0.5*std::sin(2*kPi*100.0*n/fs); d.process(x,x,l,r); if(n>2){ worst=std::max(worst,std::fabs(l-2*prev+prev2)); } prev2=prev; prev=l; ++n; };
 for(int i=0;i<20000;++i) step();
 p.iron=kSteel; d.setParams(p);
 for(int i=0;i<gap;++i) step();
 if(gap<100000){ p.iron=kNickel; d.setParams(p); }
 for(int i=0;i<20000;++i) step();
 return worst; }
int main(){ double base=run(100000); std::printf("second difference max: single toggle %.3e\n",base);
 for(int g: {4000,2048,512,64,1}) std::printf("  toggled back after %4d samples: %.3e (x%.1f)\n",g,run(g),run(g)/base); }
