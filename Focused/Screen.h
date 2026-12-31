#pragma once
#include "AldlStream.h"
#include "Fonts.h"
#include <stdio.h>
#include <math.h>

namespace focus {
using Color=uint32_t;
constexpr Color green=0x39ff14,blue=0x159bff,orange=0xff9900,red=0xff4242,gray=0xb5c2cc,
  white=0xf4fbff,grid=0x004080,pale=0x9adbb6,muted=0x77959a,band=0x071b12;
inline uint16_t rgb(Color c){return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);}
inline Color mix(Color a,Color b,float t){
  if(t<=0)return a;if(t>=1)return b;t=t*t*(3-2*t);
  Color r=0;
  for(int k=0;k<=16;k+=8){int x=(a>>k)&255,y=(b>>k)&255;r|=unsigned(x+(y-x)*t+.5f)<<k;}
  return r;
}
struct Row {const char *id,*name,*nom,*unit;int dp;};
static const Row rows[]={
 {"IAC","Idle air control","5-30 steps"," steps",0},
 {"CT","Coolant temperature",""," ~F",1},
 {"MPH","Vehicle speed","0 mph"," mph",0},
 {"MAP","Manifold pressure","101.325 kPa"," kPa",1},
 {"RPM","Engine speed","525 rpm"," rpm",0},
 {"Idle RPM","Idle speed target","525 rpm"," rpm",1},
 {"TPS","Throttle position","0 %"," %",1},
 {"ECM TPS","Scaled throttle","0 %"," %",1},
 {"INT","Short-term fuel trim","0 %"," %",1},
 {"BLM","Learned fuel trim","0 %"," %",1},
 {"O2","Oxygen sensor","0.450 V"," V",3},
 {"AF1 b6","Oxygen feedback","","",0},
 {"O2 CNT","Rich / lean crossings","","",0},
 {"VOLT","Battery voltage",""," V",1},
 {"AF1 b2","Low battery","Off","",0},
 {"FP","Fuel pump switch",""," V",1},
 {"KNOCK","Knock counter","","",0}
};
inline Color tone(const Reading&r,int i){
  float v=r.v[i];
  if(i==TPS && r.len==20){
    float volts=r.raw[8]*.0196f;
    return ((v<=1 && (volts<.50f || volts>.70f)) || (v>=95 && volts<4.40f))?orange:green;
  }
  if(i==O2)return v<.45f?blue:v>.45f?orange:green;
  if(i==RICH)return v?orange:blue;
  if(i==LOWBAT)return v?red:green;
  if(i==INT_TRIM||i==BLM)return mix(green,v<0?blue:orange,fabsf(v)/25);
  if(i==VOLT){
    const auto &car=cfg::vehicle(r.len);float diff=fmaxf(car.voltLow-v,v-car.voltHigh);
    return diff<.5f?mix(green,0xffff00,2*diff):mix(0xffff00,orange,2*diff-1);
  }
  if(i==KNOCK)return r.knockDelta<1?green:r.knockDelta==1?orange:r.knockDelta==2?red:0xd080ff;
  if(i==IDLE){
    if(!r.flag(7)||r.v[MPH]||!v||!r.v[RPM])return gray;
    float a=fabsf(v-r.v[RPM])/50;
    return a<1?mix(green,0xffff00,a):a<2?mix(0xffff00,orange,a-1):mix(orange,red,a-2);
  }
  if(i==CT){
    const auto &car=cfg::vehicle(r.len);int lo=car.coolLow,hi=car.coolHigh;
    if(v<lo)return mix(blue,green,(v-lo+60)/60);
    if(v<hi)return mix(green,0xffff00,(v-hi+10)/10);
    return v<hi+10?mix(0xffff00,orange,(v-hi)/10):mix(orange,red,(v-hi-10)/15);
  }
  return green;
}
static const char *flagName(int i,bool old){
  static const char* names[]={
    "Road speed pulse","Open-loop AIR idle","Reference pulse","Factory test","Diagnostic mode","ALDL mode",
    "Regular idle","Idle condition","Clear flood","Learn enabled","Low battery","Cold P-D decay done",
    "Async pulse","Idle feedback","Rich mixture","Closed loop","AIR switch","AIR divert",
    "Overspeed lamp","TCC solenoid","Park / neutral","High gear switch","Unused","No A/C request"};
  if(old)switch(i){
    case 1:return "ESC 43B ready";case 8:return "Clear flood *";case 11:return "4-3 downshift";
    case 13:return "Old high gear";case 18:return "A/C disabled";
  }
  return names[i];
}
struct Screen {
  uint16_t *fb;
  int clipped=0;
  void box(int x,int y,int w,int h,Color color){
    uint16_t v=rgb(color);
    for(int row=y;row<y+h;row++){
      auto p=fb+row*cfg::stride+x;
      for(int j=0;j<w;j++)*p++=v;
    }
  }
  static int index(char c){return c=='~'?95:c-32;}
  int width(const Face& f,const char*s){
    int w=0;while(*s){int i=index(*s++);w+=(f.offset[i+1]-f.offset[i])/f.height;}return w;
  }
  void txt(int x,int y,int w,const char*s,const Face &face,Color ink,int align=0){
    const Face *pf=&face;
    if(width(*pf,s)>w)pf=&small;
    const Face &f=*pf;
    int tw=width(f,s);
    if(tw>w)clipped++;
    int edge=x+w;if(align && tw<w)x+=(w-tw)/(align==1?2:1);
    y-=f.height/2;
    for(;*s;s++){
      int i=index(*s);int gw=(f.offset[i+1]-f.offset[i])/f.height;
      if(x+gw>edge)return;
      auto mask=f.alpha+f.offset[i];
      for(int a=0;a<f.height;a++)for(int b=0;b<gw;b++){
        int alpha=*mask++;if(!alpha)continue;
        auto &px=fb[(y+a)*cfg::stride+x+b];
        if(alpha==255)px=rgb(ink);
        else {Color bg=((px&0xf800)<<8)|((px&0x7e0)<<5)|((px&31)<<3);
          px=rgb(mix(bg,ink,alpha/255.f));}
      }
      x+=gw;
    }
  }
  void dot(int x,int y,Color c,bool on){
    for(int a=-7;a<=7;a++)for(int b=-7;b<=7;b++){
      int t=a*a+b*b;if(t<=48 && (on||t>=23))fb[(y+a)*cfg::stride+x+b]=rgb(c);
    }
  }
  void draw(const Dashboard& d,bool flags,unsigned now,bool demo=false){
    clipped=0;
    const bool old=d.used&&d.sample[0].len==20,stale=d.stale(now);
    const int h=old?29:24;
    char buf[48];
    box(0,0,800,480,0x020705);
    box(0,0,800,28,band);
    if(!flags){
      int x[]={0,91,300,426,554,636,718,800};
      const char* headers[]={"ID","FULL NAME","NOMINAL","LATEST","-1","-2","-3"};
      for(int i=0;i<7;i++)txt(x[i]+7,14,x[i+1]-x[i]-14,headers[i],label,i==3?green:white,i>2);
      int y=28;
      for(int i=0;i<NROWS;i++){
        if(old&&(i==IDLE||i==SCALED||i==FP))continue;
        const auto &r=rows[i];int cy=y+h/2;
        box(0,y,800,h,i%2?0x07100c:0x020705);box(426,y,128,h,i%2?0x0b2115:0x07180e);
        box(0,y,800,1,0x0a3046);
        txt(7,cy,79,r.id,label,pale);
        if(old && i==TPS){
          snprintf(buf,sizeof buf,"Throttle  %.2f V",d.sample[0].raw[8]*.0196);
          txt(99,cy,196,buf,body,white);
        }else txt(99,cy,196,r.name,body,white);
        const auto &car=cfg::vehicle(d.sample[0].len);
        const char* nom=r.nom;
        if(old && i==IAC)nom="10-40 steps";
        if(old && i==MAP_KPA)nom="28-42 kPa";
        if(old && i==RPM)nom="550-650 rpm";
        if(old && i==CT)nom="195-215 ~F";
        if(!old && i==CT){snprintf(buf,sizeof buf,"%d-%d ~F",car.coolLow,car.coolHigh);nom=buf;}
        if(i==VOLT){snprintf(buf,sizeof buf,"%.1f-%.1f V",car.voltLow,car.voltHigh);nom=buf;}
        if(i==RICH){dot(347,cy,blue,false);dot(379,cy,orange,true);}
        else txt(306,cy,114,*nom?nom:"-",body,gray,1);
        for(int j=0;j<4;j++){
          if(j>=d.used){txt(x[3+j]+2,cy,x[4+j]-x[3+j]-4,"-",body,muted,1);continue;}
          const auto &s=d.sample[j];float v=s.v[i];
          if(i==RICH||i==LOWBAT)snprintf(buf,sizeof buf,"%s",i==RICH?(v?"Rich":"Lean"):(v?"On":"Off"));
          else snprintf(buf,sizeof buf,(i==INT_TRIM||i==BLM)&&v?"%+.*f%s":"%.*f%s",r.dp,double(v),j?"":r.unit);
          Color c=tone(s,i);
          if(stale)c=mix(c,0,j?.36f:.18f);else if(j)c=mix(c,0,.23f);
          txt(x[3+j]+2,cy,x[4+j]-x[3+j]-4,buf,j?history:(width(big,buf)>124?mid:big),c,1);
        }
        y+=h;
      }
      for(int i=1;i<7;i++)box(x[i],0,1,y,grid);
    }else{
      for(int col=0;col<2;col++){
        int x=col*400;
        txt(x+8,14,80,"BIT",label,white);txt(x+100,14,144,"STATUS",label,white);
        for(int j=0;j<4;j++)txt(x+251+37*j,14,35,j==0?"Now":j==1?"-1":j==2?"-2":"-3",small,white,1);
        for(int row=0;row<12;row++){
          int i=row+col*12,y=28+31*row;
          box(x,y,400,31,row%2?0x09150f:0x020705);box(x,y,400,1,0x0a3046);
          snprintf(buf,sizeof buf,"%s b%d",i<8?"MW2":i<16?"MWAF1":"MCU2IO",i%8);
          txt(x+6,y+15,90,buf,small,pale);txt(x+100,y+15,150,flagName(i,old),body,white);
          for(int j=0;j<4;j++){
            bool valid=j<d.used&&i!=22,on=valid&&d.sample[j].flag(i);
            Color c=!valid?muted:i==14?(on?orange:blue):on?green:red;
            dot(x+268+j*37,y+15,stale?mix(c,0,.5f):c,on);
          }
        }
        box(x+94,0,1,400,grid);box(x+251,0,1,400,grid);
      }
      box(399,0,2,400,grid);box(0,400,800,36,band);
      if(d.used)snprintf(buf,sizeof buf,"Reference activity  60s    %.1f%%",double(d.sample[0].ref));
      else strcpy(buf,"Reference activity  60s    -");
      txt(10,418,360,buf,body,white);dot(399,418,green,true);txt(414,418,41,"On",body,white);
      dot(465,418,red,false);txt(480,418,40,"Off",body,white);
      txt(533,418,258,old?"* Unreliable in A058":"Orange / blue = rich / lean",small,gray,2);
    }
    footer(d,now,demo);
  }
  void footer(const Dashboard& d,unsigned now,bool demo,bool bench=false){
    const bool stale=d.stale(now);
    box(0,436,800,44,0x0d2023);
    Color status=demo||stale?orange:d.used?green:gray;
    dot(16,458,status,true);
    txt(30,458,95,bench?"TEST":demo?"DEMO":d.isSample?"SAMPLE":d.saved()?"SAVED":stale?"STALE":d.used?"LIVE":"WAITING",label,status);
    const auto& r=d.sample[0];
    if(d.used){
      auto light=[&](int x,int w,int bit,const char* on,const char* off){
        bool set=r.flag(bit);
        txt(x,458,w,set?on:off,mid,stale?muted:set?green:gray,1);
      };
      light(126,184,15,"CLOSED LOOP","OPEN LOOP");
      light(310,140,7,"IDLE","OFF IDLE");
      light(450,156,19,"TCC ON","TCC OFF");
      light(606,194,20,"PARK / NEUTRAL","DRIVE");
    }else txt(126,458,674,"Waiting for engine data",mid,gray,1);
  }
};
}

// Display-only sample frames. Never enter live history.
inline Dashboard exampleData(int n,unsigned now){
  Dashboard d;
  for(int j=3;j>=0;j--){
    uint8_t raw[23]={0xc4,0x24,0xf5,18,36,0,66,22,28,130,180,0,0,0,0xc2,141,144,3,124,96,139,42,1};
    raw[3]+=j;raw[4]+=j;raw[6]+=j;raw[7]-=j%2;raw[9]+=j;
    raw[10]=j%2?41+j:178+j;raw[14]=j%2?0x82:0xc2;
    raw[19]-=j*4;raw[15]-=j%2;raw[0]-=j==2?4:0;
    d.add(raw,n,now-200-1300*j);
  }
  return d;
}
