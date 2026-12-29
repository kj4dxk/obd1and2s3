#pragma once
#include "ClusterConfig.h"
struct PulseStats {
  struct Group {
    unsigned count=0,sum=0;
    void add(unsigned us){++count;sum+=us;}
    unsigned mean()const{return count?(sum+count/2)/count:0;}
  } zero,one;
  void add(unsigned us){(us>=cfg::oneMin?one:zero).add(us);}
};
struct RateWindow {
  unsigned durations[cfg::rateWindow]{},head=0,count=0,total=0;
  void add(unsigned ms){
    if(!ms)return;
    total-=durations[head];durations[head]=ms;total+=ms;
    head=(head+1)%cfg::rateWindow;
    if(count<cfg::rateWindow)++count;
  }
  double hz()const{return total?1000.0*count/total:0;}
};
// Anchor each continuous RMT transaction once. Callback scheduling jitter
// must not become a series of apparent changes in engine update rate.
struct CaptureClock {
  int64_t end=0;
  int64_t start(int64_t callbackUs,int64_t duration,bool last){
    int64_t first=end?end:callbackUs-duration;
    // A delayed first callback cannot push later samples into the future.
    if(first+duration>callbackUs)first=callbackUs-duration;
    end=last?0:first+duration;
    return first;
  }
};

