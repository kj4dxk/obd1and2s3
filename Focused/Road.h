#pragma once
#include "Screen.h"

namespace focus {
// Statistics belong to one live A058 PROM. Do not mix restored or demo data.
struct Road {
  Reading last{}, stop{};
  unsigned samples=0, lean=0, rich=0, crosses=0, stops=0, changes=0;
  uint64_t span=0;
  double sums[16]{};
  unsigned counts[16]{};

  void observe(const Reading& r){
    if(r.len!=20){if(last.len)*this=Road{};return;}
    if(last.len && memcmp(last.raw+1,r.raw+1,2))*this=Road{};
    unsigned dt=r.stamp-last.stamp;
    bool adjacent=last.len && dt && dt<=4000;
    if(adjacent && last.v[RPM]>0 && !r.v[RPM]){stop=last;++stops;}
    if(adjacent && last.v[RPM] && r.v[RPM] && r.flag(15)!=last.flag(15))++changes;
    if(r.flag(15) && r.v[RPM]>=400){
      ++samples;
      lean+=r.v[O2]<.20f;
      rich+=r.v[O2]>.80f;
      if(adjacent && last.flag(15) && last.v[RPM]>=400){
        span+=dt;
        crosses+=uint8_t(r.raw[19]-last.raw[19]);
      }
      float rpm=r.v[RPM], map=r.v[MAP_KPA];
      if(rpm>=450){
        int cell=4*((map>=40)+(map>=60)+(map>=80))+(rpm>=700)+(rpm>=1200)+(rpm>=2000);
        ++counts[cell];sums[cell]+=r.raw[18];
      }
    }
    last=r;
  }

  void paint(Screen& s,bool stale,const char* status) const {
    s.box(0,0,800,480,0x020705);
    char line[120];
    snprintf(line,sizeof line,"1991 C1500    /    PROM %02X%02X    /    %s",last.raw[1],last.raw[2],stale?"STALE":"LIVE");
    s.txt(20,30,760,line,big,stale?orange:green);
    snprintf(line,sizeof line,"Closed-loop samples %u     Loop changes %u",samples,changes);
    s.txt(20,80,760,line,body,white);
    if(samples)snprintf(line,sizeof line,"Below 0.20 V   %.1f%%      Above 0.80 V   %.1f%%",100.*lean/samples,100.*rich/samples);
    s.txt(20,116,760,samples?line:"Waiting for closed loop",body,pale);
    if(span)snprintf(line,sizeof line,"O2 crosses / 10 s    %.1f",10000.*crosses/span);
    s.txt(20,152,760,span?line:"O2 crosses / 10 s    --",body,white);
    s.txt(20,199,760,"Estimated BLM counts    /    MAP rows, RPM columns",body,gray);
    for(int i=0;i<16;i++){
      if(counts[i])snprintf(line,sizeof line,"%.1f",sums[i]/counts[i]);
      s.txt(20+185*(i%4),235+30*(i/4),165,counts[i]?line:"--",body,counts[i]?green:gray);
    }
    snprintf(line,sizeof line,"Stops (includes key-off)   %u",stops);
    s.txt(20,365,760,line,body,white);
    if(stops)snprintf(line,sizeof line,"Before stop    %.0f rpm    MAP %.1f kPa    TPS %.1f%%    O2 %.2f V",
        stop.v[RPM],stop.v[MAP_KPA],stop.v[TPS],stop.v[O2]);
    s.txt(20,405,760,stops?line:"No running-to-zero transition",body,pale);
    s.txt(20,451,760,status,body,gray);
  }
};
}
