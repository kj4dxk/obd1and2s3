#pragma once
#include "Gauges.h"

namespace focus {
enum class Page { Table, Dials, Link, Flags };
inline Page next(Page p){
  return p==Page::Table?Page::Dials:p==Page::Dials?Page::Link:Page::Table;
}
// Each framebuffer retains its own last painted fields.
struct LinkCache {
  struct Entry {char value[80];Color color;};
  Entry fields[22]{};
  bool valid=false;
  unsigned changed=0;
  bool update(int id,const char* text,Color ink){
    Entry &e=fields[id];
    if(valid&&e.color==ink&&!strcmp(e.value,text))return false;
    snprintf(e.value,sizeof e.value,"%s",text);e.color=ink;++changed;
    return true;
  }
};
struct Display: Gauges {
  LinkCache cache[2]{};
  unsigned buffer=0;
  void invalidate(){cache[buffer].valid=false;}
  void connection(const Dashboard& d,const ProfileDetector& pd,unsigned now,bool demo,const char* sd="SD unavailable",bool sdError=false){
    clipped=0;
    const Reading& s=d.sample[0];
    bool valid=d.used,old=s.len==20,stale=d.stale(now);
    Color state=demo||stale?orange:valid?green:pale;
    char buf[96];
    auto &c=cache[buffer];c.changed=0;
    if(!c.valid){
      box(0,0,800,480,0x040e0e);
      box(0,0,800,50,band);
      txt(14,25,286,"ALDL CONNECTION",big,white);
      box(0,436,800,44,band);
      txt(532,458,252,"32 GB SD Card Max",body,gray,2);
    }
    const char* title=demo?"DEMO   /   SIMULATED DATA":d.isSample?"SAMPLE   /   G2500 HISTORY":d.saved()?"SAVED   /   SD HISTORY":pd.recovering?"REACQUIRING STREAM":stale?"STALE   /   LAST MATCH":valid?"LIVE   /   AUTO SELECTED":pd.count?"VERIFYING STREAM":"LISTENING   /   AUTO";
    if(c.update(18,title,state)){
      box(300,0,500,50,band);txt(300,25,485,title,mid,state,2);
    }
    auto field=[&](int col,int i,const char* labelText,const char* value,Color ink=white){
      if(!c.update(col*9+i,value,ink))return;
      int x=col*400,y=50+i*32;
      box(x+col,y,399,32,i%2?0x071b19:0x061311);
      txt(x+12,y+16,134,labelText,body,pale);
      txt(x+148,y+16,244,value,label,ink);
    };
    const auto& car=cfg::vehicle(s.len);
    field(0,0,"Vehicle profile",valid?car.name:"Awaiting match",state);
    field(0,1,"Engine",cfg::engine);
    field(0,2,"Transmission",cfg::transmission);
    field(0,3,"VIN",valid?car.vin:"-");
    field(0,4,"Expected ECM",valid?car.ecm:"-",orange);
    field(0,5,"Mask",valid?car.mask:"-",orange);
    field(0,6,"WinALDL",valid?car.win:"-");
    snprintf(buf,sizeof buf,"%s   /   %d bytes",car.stream,s.len);
    field(0,7,"Decoder",valid?buf:"A058 or A179",state);
    unsigned prom=(s.raw[1]<<8)|s.raw[2];
    snprintf(buf,sizeof buf,"%u   /   0x%04X",prom,prom);
    field(0,8,"PROM ID",valid?buf:"-");
    snprintf(buf,sizeof buf,"GPIO%d   /   RMT RX only",cfg::rxPin);
    field(1,0,"Input",buf);
    snprintf(buf,sizeof buf,"OBD-I   /   %d baud",cfg::baud);
    field(1,1,"Protocol",buf);
    field(1,2,"Active pulse",demo?"Simulated":!valid||pd.activePolarity<0?"Auto":pd.activePolarity?"Low":"High");
    if(pd.count&&!demo)snprintf(buf,sizeof buf,"%s  %04X   /   %d of 3",cfg::vehicle(pd.key>>16).stream,unsigned(pd.key&65535),pd.count);
    else strcpy(buf,demo?"Preview":valid&&!stale?"3 of 3 confirmed":"Scanning both profiles");
    field(1,3,"Detection",buf);
    snprintf(buf,sizeof buf,"%.2f s",(now-s.stamp)*.001);
    if(d.saved()){
      long long sec=d.savedTicks/10;
      snprintf(buf,sizeof buf,"Day %lld   %02d:%02d:%02d.%d",sec/86400,int(sec/3600%24),int(sec/60%60),int(sec%60),int(d.savedTicks%10));
    }
    field(1,4,d.saved()?"Log time":"Sample age",valid?buf:"-",state);
    if(!valid||demo||!pd.interval)strcpy(buf,"- ms   /   - Hz");
    else if(stale)snprintf(buf,sizeof buf,"%lu ms   /   - Hz",(unsigned long)pd.interval);
    else snprintf(buf,sizeof buf,"%lu ms   /   %.2f Hz",(unsigned long)pd.interval,pd.rate.hz());
    field(1,5,"Interval / avg",buf,stale?gray:white);
    snprintf(buf,sizeof buf,"%lu",(unsigned long)pd.accepted);
    field(1,6,"Accepted",demo?"-":buf);
    snprintf(buf,sizeof buf,"%lu sync   /   %lu queue",(unsigned long)pd.losses,(unsigned long)pd.overruns);
    field(1,7,"RX errors",demo?"-":buf,pd.overruns?orange:white);
    if(valid&&!demo&&pd.pulses.zero.count&&pd.pulses.one.count)
      snprintf(buf,sizeof buf,"%u   /   %u us",pd.pulses.zero.mean(),pd.pulses.one.mean());
    else strcpy(buf,"-   /   - us");
    field(1,8,"Mean 0 / 1",buf,stale?gray:white);
    if(!c.valid)box(399,50,2,288,0x235047);
    const char *caption=valid?"LAST PAYLOAD   /   HEX":"WAITING FOR THREE MATCHING FRAMES";
    if(c.update(19,caption,pale)){
      box(0,338,800,30,0x10332b);
      txt(12,353,400,caption,label,pale);
      snprintf(buf,sizeof buf,"Vehicle data configured    /    UART0 %d",cfg::uartBaud);
      txt(410,353,377,buf,small,gray,2);
    }
    buf[0]=0;
    for(int i=0;i<s.len;i++)snprintf(buf+2*i,3,"%02X",unsigned(s.raw[i]));
    if(c.update(20,buf,stale?gray:white)){
      box(0,368,800,68,0x040e0e);
      if(valid){
        for(int i=0;i<s.len;i++){
          snprintf(buf,sizeof buf,"%02X",unsigned(s.raw[i]));
          txt(8+34*i,401,34,buf,mid,i==1||i==2?0x42e8ff:stale?gray:white,1);
        }
      }else txt(12,401,776,"A058   /   20 bytes   /   C1500               A179   /   23 bytes   /   G2500",mid,white,1);
    }
    if(c.update(21,sd,sdError?orange:pale)){
      box(0,436,532,44,band);
      txt(12,458,516,sd,mid,sdError?orange:pale);
    }
    c.valid=true;
  }
};
}
