// Keep checks and test input active under optimized builds.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Focused/Connection.h"
#include "../Focused/Road.h"
#include <assert.h>
#include <initializer_list>
uint16_t fb[800*480];
void save(const char* file,const Dashboard& d,bool flags,unsigned now){
 focus::Screen screen{fb};
 screen.draw(d,flags,now,!d.stale(now)&&d.used);
 printf("%s clipped %d\n",file,screen.clipped);
 FILE *f=fopen(file,"wb");fwrite(fb,2,800*480,f);fclose(f);
 assert(!screen.clipped);
}
void replay(int n,int invert,int gap){
 AldlStream s[2];int frames=0;
 auto pulse=[&](bool x,int us){
  for(int i=0;i<2;i++){
   int ready=s[i].run((x!=invert)!=bool(i),us);
   if(ready){assert(n==ready && i==invert);frames++;
    for(int k=0;k<n;k++)assert(s[i].bytes[k]==uint8_t(k*37+255));
    s[1-i].clear();return;}
  }
 };
 auto bit=[&](int one){int high=one?5250:500;pulse(1,high);pulse(0,6250-high);};
 for(int f=0;f<6;f++){
  for(int i=0;i<9;i++)bit(1);
  for(int k=0;k<n;k++){bit(0);for(int j=7;j>=0;j--)bit(((k*37+255)>>j)&1);}
  if(gap)for(auto &c:s)c.gap();
 }
 assert(frames==((n==20||n==23)?5:0));
}
void gauge(const char *file,const Dashboard &d,unsigned now){
 focus::Gauges screen{};screen.fb=fb;screen.init();focus::Bounds history;
 for(int j=d.used-1;j>=0;j--)history.observe(d.sample[j]);
 screen.paint(d,now,d.used&&!d.stale(now),history);
 assert(!screen.clipped);
 if(file){FILE *f=fopen(file,"wb");fwrite(fb,2,800*480,f);fclose(f);}
}
void linkPreview(const char *file,const Dashboard &d,const ProfileDetector& p,unsigned now,bool demo=false){
 focus::Display ui{};ui.fb=fb;
 ui.connection(d,p,now,demo);assert(!ui.clipped);
 FILE *f=fopen(file,"wb");fwrite(fb,2,800*480,f);fclose(f);
}
static void batched(int n){
  CaptureClock clock;ProfileDetector p;AldlStream decoder;Dashboard d;
  unsigned cells=9*(n+1);
  int batch=0;
  for(unsigned i=0;i<cells*16;i+=48){
    int64_t start=clock.start((i+48)*6250LL+100+(batch++%3)*4200,300000,false);
    for(unsigned j=0;j<48;j++){
      unsigned high=(i+j)%cells<9?5250:500;
      unsigned ms=unsigned((start+(j+1)*6250)/1000);
      assert(!decoder.run(true,high,ms));
      int size=decoder.run(false,6250-high,ms);
      if(size){
        assert(size==n);
        if(p.feed(d,decoder.bytes,size,ms,0)){
          assert(p.interval==1350||(n==20&&(p.interval==1181||p.interval==1182)));
          assert(decoder.completed.zero.mean()==500&&decoder.completed.one.mean()==5250);
          p.pulses=decoder.completed;
        }
      }
    }
  }
  assert(p.rate.count==8&&fabs(p.rate.hz()-160.0/cells)<.0001);
  printf("PASS %d bytes, jittered 48-symbol batches, %u ms, %.4f Hz\n",n,p.interval,p.rate.hz());
  static uint16_t doubleBuffer[2][800*480];
  focus::Display ui{},reference{}; reference.fb=fb;
  for(int i=0;i<12;i++){
    int k=i%2;ui.buffer=k;ui.fb=doubleBuffer[k];
    if(i==6){p.overruns++;p.resetReceiver();d.interrupted=true;}
    if(i==8){auto saved=d.sample[0];for(int j=0;j<3;j++)p.feed(d,saved.raw,n,41000+j*1350,1);}
    unsigned now=d.sample[0].stamp+250*(i+1);
    ui.connection(d,p,now,false,"SD logging   /   15 frames saved");
    reference.invalidate();reference.connection(d,p,now,false,"SD logging   /   15 frames saved");
    assert(!memcmp(ui.fb,fb,sizeof fb)&&!ui.clipped);
    if(i==2)assert(ui.cache[k].changed==1);
    if(i==6)assert(d.stale(now)&&p.recovering&&p.overruns==1);
    if(i==8)assert(!d.stale(now)&&!p.recovering&&p.overruns==1);
  }
  puts("PASS alternating buffers match full redraw, age-only change, recovery and reacquisition");
}
int main(){
 {
   focus::Road road;
   Reading r{};
   uint8_t raw[23]{};
   raw[14]=128;raw[19]=254;raw[7]=24;raw[18]=128;
   r.decode(raw,20,1000);road.observe(r);
   raw[19]=2;r.decode(raw,20,3000);road.observe(r);
   assert(road.crosses==4 && road.span==2000 && road.counts[0]==2);
   raw[7]=0;r.decode(raw,20,4000);road.observe(r);
   assert(road.stops==1 && road.stop.v[RPM]==600);
   focus::Screen view{fb};
   road.paint(view,false,"Event bookmarked on SD");assert(!view.clipped);
   raw[7]=24;r.decode(raw,20,9000);road.observe(r);
   assert(road.crosses==4);
   raw[1]=8;r.decode(raw,20,10000);road.observe(r);
   assert(!road.stops && road.samples==1);
   r.decode(raw,23,11000);road.observe(r);assert(!road.last.len);
 }
 batched(20);batched(23);
 {
   Dashboard stored=exampleData(23,5200),live{};
   stored.savedTicks=1012345;
   ProfileDetector detector;
   focus::Display ui{};ui.fb=fb;ui.init();
   auto snap=[&](const char* file){
     assert(!ui.clipped);
     FILE* f=fopen(file,"wb");fwrite(fb,2,800*480,f);fclose(f);
   };
   ui.draw(stored,false,100);
   snap("sd-start.raw");
   ui.connection(stored,detector,100,false,"SD ready");
   snap("sd-connection.raw");
   uint8_t data[20]={};
   for(int i=0;i<3;i++){
     assert(detector.feed(live,data,20,1000+i*1200,0)==(i==2));
     if(i<2)assert(!live.used&&!detector.accepted);
   }
   assert(live.used==3&&live.sample[0].len==20&&!live.saved());
   detector.expire(live,9000);
   assert(live.stale(9000)&&live.used==3&&live.sample[0].len==20);
   assert(stored.saved()&&stored.used==4&&detector.accepted==3);
   puts("PASS isolated saved readings, live handoff and disconnect retention");
 }
 using focus::Page;
 auto page=Page::Table;
 for(auto dest:{Page::Dials,Page::Link,Page::Table}){
   page=focus::next(page);assert(page==dest);
 }
 {
   ProfileDetector p;Dashboard d;unsigned now=0;
   linkPreview("link-wait.raw",d,p,now);
   for(int n:{23,20,23}){
     auto r=exampleData(n,5200).sample[0];
     int polarity=n==20;
     for(int i=0;i<3;i++){
       now+=n==20?1181:1350;
       assert(p.feed(d,r.raw,n,now,polarity)==(i==2));
       if(i==0)linkPreview("link-pending.raw",d,p,now);
     }
     assert(p.activePolarity==polarity&&d.used==3&&d.sample[0].len==n);
     assert(p.interval==(n==20?1181:1350));
     p.pulses={};p.pulses.add(500);p.pulses.add(5250);
     linkPreview(n==20?"link91-live.raw":"link92-live.raw",d,p,now+200);
     linkPreview(n==20?"link91.raw":"link92.raw",d,p,now+200,true);
   }
   assert(p.accepted==9);
   auto s=d.sample[0];
   p.invalid(0);assert(p.losses==1);
   assert(!p.feed(d,s.raw,23,now+=1250,1));
   assert(p.feed(d,s.raw,23,now+=1250,0));
   assert(p.activePolarity==0&&p.count==0);
   now+=5000;p.expire(d,now);assert(!p.selected&&d.stale(now));
   linkPreview("link-stale.raw",d,p,now);
   for(int i=0;i<3;i++)assert(p.feed(d,s.raw,23,now+=1350,1)==(i==2));
   assert(p.activePolarity==1&&p.accepted==13);
   puts("PASS table/gauges/connection cycle, A179 -> A058 -> A179, polarity, stale and reacquisition");
 }

 {
   AldlStream stream;
   unsigned stamp=100;
   auto bit=[&](bool v){
     unsigned high=v?5250:500;
     assert(!stream.run(true,high,stamp));
     return stream.run(false,6250-high,stamp+=6);
   };
   auto packet=[&](){
     for(int j=0;j<9;j++)assert(!bit(true));
     for(int j=0;j<207;j++)assert(!bit(false));
   };
   packet();stream.gap();stamp+=60000;
   packet(); // no old payload may be published after a minute offline
   for(int j=0;j<8;j++)assert(!bit(true));
   assert(!stream.run(true,2400,stamp));
   assert(!stream.run(false,100,stamp));
   assert(!stream.locked);
   puts("PASS reconnect discards pending payload and short sync cannot publish");
 }
 focus::Tap t;int taps=0;
 for(int n:{-1,1,1,-1,1,0,-1,1,0,2,1,0})taps+=t.update(n);
 assert(taps==2);
 puts("PASS touch, hold, missing report, release, second touch, multi-touch");
 gauge("gauge-wait.raw",Dashboard{},0);
 {
   ProfileDetector pd;Dashboard d;uint8_t raw[23]={};
   assert(!pd.feed(d,raw,20,1000,1));
   assert(!pd.feed(d,raw,20,2000,1));
   pd.invalid(1);
   assert(!pd.feed(d,raw,20,3000,1));
   assert(!pd.feed(d,raw,20,4000,1));
   assert(pd.feed(d,raw,20,5000,1));
   assert(d.used==3 && d.sample[2].stamp==3000);
   assert(!pd.feed(d,raw,23,6000,1));
   assert(pd.feed(d,raw,20,7000,1));
   assert(!pd.feed(d,raw,23,8000,1));
   raw[1]=42;
   assert(!pd.feed(d,raw,23,9000,1));
   assert(!pd.feed(d,raw,23,10000,1));
   assert(pd.feed(d,raw,23,11000,1));
   assert(d.used==3 && d.sample[2].len==23 && d.stale(16001));
   assert(!pd.feed(d,raw,23,17000,1));
   puts("PASS three matching frames, bad frames, PROM change, profile change and timeout");
 }
 for(int n=19;n<=25;n++)for(int i=0;i<4;i++)replay(n,i&1,i>>1);
 puts("PASS continuous and gap-separated frames, both polarities, lengths 19-25");
 FILE *csv=fopen("values.csv","w");
 for(int n=20;n<=23;n+=3){
  Dashboard d; uint8_t p[23]={};
  for(int k=0;k<256;k++){
   for(int j=0;j<23;j++)p[j]=(k+j*31)&255;
   d.add(p,n,k*1300);
   gauge(nullptr,d,k*1300);fprintf(csv,"%d,%d",n,k);
   for(float v:d.sample[0].v)fprintf(csv,",%.8g",double(v));
   fprintf(csv,"\n");
  }
  d=exampleData(n,5200);
  gauge(n==20?"gauge91.raw":"gauge92.raw",d,5200);
  gauge("gauge-stale.raw",d,11000);
  save(n==20?"1991.raw":"1992.raw",d,false,5200);
  save(n==20?"flags91.raw":"flags92.raw",d,true,5200);
  save("stale.raw",d,false,11000);
 }
 fclose(csv); save("waiting.raw",Dashboard{},false,0);
}
