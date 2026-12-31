#pragma once
#include "ReceiverStats.h"
#include <string.h>
// From kj4dxk/OBD1and2 g2500_aldl/{decoder,a058,a179,transport}.py, 7efdab7.
enum Metric {IAC,CT,MPH,MAP_KPA,RPM,IDLE,TPS,SCALED,INT_TRIM,BLM,O2,RICH,CROSS,VOLT,LOWBAT,FP,KNOCK,NROWS};
struct Reading {
  uint8_t raw[23]{};
  int len=0;
  float v[NROWS]{};
  unsigned stamp=0;
  float ref=0;
  int knockDelta=0;
  bool flag(int n) const {return raw[n<8?0:n<16?14:16] & (1u<<(n%8));}
  void decode(const uint8_t *p,int n,unsigned now){
    len=n; stamp=now; memcpy(raw,p,n);
    bool newer=n==23;
    static const uint8_t counts[]={0,12,13,14,16,18,21,23,26,30,34,39,44,50,56,64,72,81,92,102,114,126,139,152,165,177,189,199,209,218,225,231,237,241,245,247,250,251,253};
    float c=-40;
    for(int i=1;i<39;i++){
      int hi=i==38&&!newer?255:counts[i], lo=counts[i-1];
      if(p[4]<=hi){
        int a=i==1?200:160-i*5,b=i==38?-40:155-i*5;
        c=a+(b-a)*float(p[4]-lo)/(hi-lo);break;
      }
    }
    v[IAC]=p[3];v[CT]=c*1.8f+32;v[MPH]=p[5];v[MAP_KPA]=(p[6]+28.06f)*.36900368333f;
    v[RPM]=p[7]*25;v[TPS]=(p[8]*(newer?5.f/255:.0196f)-.54f)*100/(4.60f-.54f);
    v[INT_TRIM]=(p[9]-128)*100.f/128;v[BLM]=(p[18]-128)*100.f/128;
    v[O2]=newer?p[10]/226.f:p[10]*.00434f;v[RICH]=flag(14);v[CROSS]=p[19];
    v[VOLT]=p[15]*.1f;v[LOWBAT]=flag(10);v[KNOCK]=p[17];
    if(newer){v[FP]=p[20]*.1f;v[IDLE]=p[21]*12.5f;v[SCALED]=p[22]/2.55f;}
  }
};
struct Dashboard {
  Reading sample[4]{};
  int used=0,refCount=0;
  bool isSample=false;
  int64_t savedTicks=-1;
  bool saved()const{return savedTicks>=0;}
  bool interrupted=false;
  uint32_t times[64]{};bool refs[64]{};
  bool stale(unsigned now)const{return used && (saved()||interrupted||now-sample[0].stamp>=cfg::staleMs);}
  void add(const uint8_t *p,int n,unsigned now){
    if(n!=20&&n!=23)return;
    if(used && (sample[0].len!=n||stale(now)))used=refCount=0;
    for(int i=3;i>0;--i)sample[i]=sample[i-1];
    Reading r{};r.decode(p,n,now);
    if(used){int old=sample[1].raw[17];r.knockDelta=p[17]-old;
      if(old>=240 && p[17]<=15)r.knockDelta+=256;}
    int sum=r.flag(2),k=1;
    for(int i=0;i<refCount&&k<64;i++)if(now-times[i]<60000)k++;
    for(int i=k-1;i>0;--i){times[i]=times[i-1];refs[i]=refs[i-1];sum+=refs[i];}
    times[0]=now;refs[0]=r.flag(2);refCount=k;r.ref=sum*100.f/k;
    sample[0]=r;if(used<4)++used;
  }
};
// Positive or negative active pulses. Require an entire sync-delimited payload.
// A long idle can separate groups, but never publishes a payload by itself.
struct AldlStream {
  unsigned width=0,ones=0,bit=0,n=0,lastPulse=0;
  int pendingLength=0;
  PulseStats pulses{},completed{};
  uint8_t bytes[23]{},acc=0;
  bool locked=false,delimiter=false,bad=false;
  void clear(){*this=AldlStream{};}
  void gap(){
    width=0;ones=0;pendingLength=0;
    if(bit || (n!=20 && n!=23))clear();
    else delimiter=true;
  }
  int run(bool active,unsigned us,unsigned now=0){
    if(!us)return 0;
    if(now-lastPulse>=cfg::staleMs)clear();
    lastPulse=now;
    if(!active){
      if(width && (width+us<cfg::bitMin || width+us>cfg::bitMax)){
        if(width+us>cfg::bitMax)gap();else clear();
      }
      if(width&&locked)pulses.add(width);
      if(pendingLength){completed=pulses;pulses={};}
      width=0;
      int ready=pendingLength;pendingLength=0;
      return ready;
    }
    if(width || us<cfg::pulseMin || us>cfg::pulseMax || (us>cfg::zeroMax && us<cfg::oneMin)){clear();return 0;}
    width=us;bool one=us>=cfg::oneMin;
    if(!locked || delimiter || (!bit && one)){
      if(one){
        delimiter=true;
        if(++ones==9){
          bad=locked&&n!=20&&n!=23;
          // Wait for the trailing half of sync bit nine before committing.
          pendingLength=locked&&(n==20||n==23)?int(n):0;
          if(!pendingLength)pulses={};
          n=ones=0;locked=true;delimiter=false;
          return 0;
        }
        return 0;
      }
      if(!locked || n){clear();return 0;}
      delimiter=false;ones=0;
    }
    if(!bit){bit=1;acc=0;return 0;}
    acc=uint8_t((acc<<1)|one);
    if(++bit==9){
      if(n==23){clear();return 0;}
      bytes[n++]=acc;bit=0;
    }
    return 0;
  }
};
struct ProfileDetector {
  uint32_t selected=0,key=0,last=0,stamp[3]{};
  uint8_t pending[3][23]{};
  int count=0,polarity=-1;
  uint32_t accepted=0,losses=0,interval=0;
  int activePolarity=-1;
  uint32_t overruns=0;
  bool recovering=false;
  RateWindow rate{};
  PulseStats pulses{};
  void resetReceiver(){
    recovering=true;selected=key=0;count=0;polarity=activePolarity=-1;
    interval=0;rate={};pulses={};
  }
  void invalid(int k){
    if(k==polarity)count=0;
    if(k==activePolarity&&selected)++losses;
  }
  void expire(const Dashboard &d,unsigned now){
    if(now-last>=cfg::staleMs)count=0;
    if(d.stale(now))selected=0;
  }
  bool feed(Dashboard &d,const uint8_t *p,int n,unsigned now,int k){
    expire(d,now);
    last=now;
    if(n!=20&&n!=23){invalid(k);return false;}
    uint32_t id=(n<<16)|(p[1]<<8)|p[2];
    if(id==selected&&activePolarity==k){
      interval=now-d.sample[0].stamp;rate.add(interval);
      count=0;d.add(p,n,now);++accepted;return true;
    }
    if(key!=id||polarity!=k)count=0;
    key=id;polarity=k;
    memcpy(pending[count],p,n);stamp[count++]=now;
    if(count<3)return false;
    recovering=false;rate={};rate.add(stamp[1]-stamp[0]);rate.add(stamp[2]-stamp[1]);
    activePolarity=k;interval=stamp[2]-stamp[1];accepted+=3;
    selected=id;count=0;d=Dashboard{};
    for(int j=0;j<3;j++)d.add(pending[j],n,stamp[j]);
    return true;
  }
};
