#pragma once
#include "Screen.h"
namespace focus {
struct Tap {
  bool down=false;
  bool update(int n){
    if(n<0)return false;
    bool hit=!down&&n==1;
    down=n>0;
    return hit;
  }
};
struct Dial {int id;const char *title;int lo,hi;float refA,refB;};
static constexpr Dial dials[]={
 {RPM,"RPM",0,6000,525,525},{MPH,"MPH",0,100,0,0},
 {CT,"COOLANT  ~F",0,260,0,0},{TPS,"TPS  %",0,100,0,0},
 {MAP_KPA,"MAP  kPa",0,110,101.325f,101.325f},{O2,"O2  V",0,1,.45f,.45f},
 {VOLT,"BATTERY  V",0,18,0,0},{IAC,"IAC  steps",0,255,5,30},
 {BLM,"BLM  %",-100,100,0,0},{INT_TRIM,"INT  %",-100,100,0,0}
};
struct Bounds {
  int key=0;
  float low[10]{},high[10]{};
  void observe(const Reading&r){
    int k=(r.len<<16)|(r.raw[1]<<8)|r.raw[2];
    for(int i=0;i<10;i++){
      float v=r.v[dials[i].id];
      if(k!=key||v<low[i])low[i]=v;
      if(k!=key||v>high[i])high[i]=v;
    }
    key=k;
  }
};
struct Gauges: Screen {
  // Fixed 270-degree scale. Build the direction table once, outside the frame loop.
  int16_t ux[361],uy[361];
  void init(){
    for(int i=0;i<=360;i++){
      float angle=(135+i*.75f)*.01745329252f;
      ux[i]=lroundf(1024*cosf(angle));uy[i]=lroundf(1024*sinf(angle));
    }
  }
  int cx,cy;
  void stroke(int a,int r0,int r1,int w,Color c){
    for(int r=r0;r<=r1;r++){
      int x=cx+((ux[a]*r+512)>>10),y=cy+((uy[a]*r+512)>>10);
      box(x-w/2,y-w/2,w,w,c);
    }
  }
  void paint(const Dashboard& d,unsigned now,bool demo,const Bounds& seen,bool bench=false){
    clipped=0;
    const Reading &s=d.sample[0];
    bool valid=d.used,stale=d.stale(now);
    for(int j=0;j<10;j++){
      int x=j%5*160,y=j/5*218;
      cx=x+80;cy=y+100;
      Dial q=dials[j];
      const auto &car=cfg::vehicle(s.len);
      if(q.id==CT){q.refA=car.coolLow;q.refB=car.coolHigh;}
      if(q.id==VOLT){q.refA=car.voltLow;q.refB=car.voltHigh;}
      auto angle=[&](float v){return int(360*fminf(1,fmaxf(0,(v-q.lo)/(q.hi-q.lo)))+.5f);};
      float v=s.v[q.id];
      bool tach=q.id==RPM,warning=tach&&valid&&car.rpmWarning>0;
      Color c=valid?tone(s,q.id):muted;
      if(warning&&v>=car.rpmWarning)c=red;
      if(stale)c=muted;
      box(x,y,160,218,0x061310);
      box(x,y,160,1,0x214138);box(x,y,1,218,0x214138);
      txt(x+2,y+16,156,q.title,mid,white,1);
      for(int a=0;a<=360;a++){
        Color ink=a<10||a>350||(warning&&a>=angle(car.rpmWarning))?0xed4942:0x285049;
        stroke(a,55,61,2,ink);
      }
      for(int a=0;a<=360;a+=36)stroke(a,49,55,2,0x67b8cf);
      if(valid){
        int a=angle(q.refA),b=angle(q.refB);
        for(int t=a;t<=b;t++)stroke(t,45,50,a==b?4:2,green);
        if(seen.key){
          stroke(angle(seen.low[j]),64,68,2,white);
          stroke(angle(seen.high[j]),64,68,2,white);
        }
      }
      bool target=tach&&s.len==23&&s.v[IDLE]>0;
      Color cyan=stale?muted:0x42e8ff;
      if(target){
        int a=angle(s.v[IDLE]);
        for(int r=8;r<50;r+=7)stroke(a,r,r+3,2,cyan);
        stroke(a,53,62,4,cyan);
      }
      if(valid)stroke(angle(v),0,51,3,c);
      dot(cx,cy,c,true);
      char buf[32];
      for(int i=0;i<3;i++){
        snprintf(buf,sizeof buf,"%g",q.lo+(q.hi-q.lo)*.5*i);
        if(i==1)txt(cx-23,cy+29,46,buf,dialScale,gray,1);
        else txt(x+(i?119:1),cy+49,40,buf,dialScale,gray,1);
      }
      if(target){snprintf(buf,sizeof buf,"Idle %g",double(s.v[IDLE]));txt(x+39,cy+49,82,buf,dialScale,cyan,1);}
      box(x+8,y+166,144,44,0x010705);
      if(valid)snprintf(buf,sizeof buf,(q.id==INT_TRIM||q.id==BLM)&&v?"%+.*f":"%.*f",rows[q.id].dp,double(v));
      else strcpy(buf,"-");
      txt(x+9,y+188,142,buf,dialValue,c,1);
    }
    footer(d,now,demo,bench);
  }
};
}
