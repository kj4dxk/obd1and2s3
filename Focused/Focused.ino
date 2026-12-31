// Waveshare LCD-7 touch or LCD-7B non-touch. See Build-Display.ps1.
// GPIO6 after the divider. UART0 (CH343) at 115200. No ALDL transmission.
#include "Connection.h"
#include "Road.h"
#include "Panel.h"
#include "CardLogger.h"
#include <sys/time.h>
#include "esp_timer.h"
#include "driver/rmt_rx.h"
#include "driver/gpio.h"

static Dashboard dash,preview,sampleHistory;
static int demoBytes=0;
static ProfileDetector profile;
static focus::Display screen{};
static focus::Tap touch;
static focus::Road road;
static bool roadPage=false;
static int64_t roadTime=-1;
static focus::Bounds liveRange,previewRange,savedRange;
static bool haveHistory=false;
static focus::Page page=focus::Page::Dials;
static bool benchmark=false;
static uint32_t started,firstScan,frames,drawUs,submitUs;
static bool lastStale=false;
static AldlStream candidate[2];
static bool dirty=true;
static unsigned lastFrame=0;
static rmt_channel_handle_t rx;
static rmt_receive_config_t timing;
static rmt_symbol_word_t capture[cfg::captureSize];
struct Capture { uint32_t word; int64_t endUs; };
static QueueHandle_t samples;
static volatile bool overflow=false;
static CaptureClock clockRx;
static bool rxEnabled=false,rxRetry=false;
static unsigned retryAt=0;

static bool received(rmt_channel_handle_t,const rmt_rx_done_event_data_t *e,void*){
  BaseType_t wake=pdFALSE;
  // Reconstruct symbol boundaries instead of assigning a whole batch one loop time.
  int64_t end=esp_timer_get_time(),duration=0;
  for(size_t i=0;i<e->num_symbols;i++)
    duration+=e->received_symbols[i].duration0+e->received_symbols[i].duration1;
  int64_t us=clockRx.start(end,duration,e->flags.is_last);
  for(size_t i=0;i<e->num_symbols;i++){
    const auto &sym=e->received_symbols[i];
    us+=sym.duration0+sym.duration1;
    Capture item{sym.val,us};
    if(item.word&&!xQueueSendFromISR(samples,&item,&wake))overflow=true;
  }
  if(e->flags.is_last){Capture end{};if(!xQueueSendFromISR(samples,&end,&wake))overflow=true;}
  return wake==pdTRUE;
}
static bool arm(){
  if(!rxEnabled)rxEnabled=rmt_enable(rx)==ESP_OK;
  return rxEnabled&&rmt_receive(rx,capture,sizeof capture,&timing)==ESP_OK;
}
static void recoverRx(){
  if(!rxRetry){
    if(overflow)++profile.overruns;
    profile.resetReceiver();dash.interrupted=dash.used>0;dirty=true;
    for(auto &s:candidate)s.clear();
  }
  if(rxEnabled&&rmt_disable(rx)==ESP_OK)rxEnabled=false;
  if(!rxEnabled){
    xQueueReset(samples);clockRx={};overflow=false;
    if(arm()){rxRetry=false;Serial0.println("RMT restarted, verifying ALDL");return;}
  }
  retryAt=millis();rxRetry=true;
}
static void pulse(bool level,unsigned us,int64_t endUs){
  for(int k=0;k<2;k++){
    auto &s=candidate[k];bool wasLocked=s.locked;int n=s.run(level!=bool(k),us,uint32_t(endUs/1000));
    if((wasLocked&&!s.locked)||s.bad){profile.invalid(k);s.bad=false;}
    if(!n)continue;
    candidate[1-k].clear();
    uint32_t before=profile.accepted,stamp=uint32_t(endUs/1000);
    if(profile.feed(dash,s.bytes,n,stamp,k)){
      profile.pulses=s.completed;
      if(benchmark)Serial0.println("Benchmark canceled by live ALDL");
      benchmark=false;demoBytes=0;dirty=true;
      // The RTC-backed system clock supplies elapsed time. Ignore its calendar date.
      timeval tv{};gettimeofday(&tv,nullptr);
      int64_t elapsed=tv.tv_sec*1000LL+tv.tv_usec/1000-(esp_timer_get_time()-endUs)/1000;
      int fresh=int(profile.accepted-before);
      for(int j=fresh-1;j>=0;j--){
        const auto &reading=dash.sample[j];
        liveRange.observe(reading);
        road.observe(reading);
        if(reading.len!=20){roadPage=false;cardlog::markState=0;}
        roadTime=elapsed-uint32_t(stamp-reading.stamp);
        cardlog::submit(reading,roadTime);
      }
    }
    Serial0.printf("%s %s ",cfg::vehicle(n).stream,k?"LOW":"HIGH");
    for(int i=0;i<n;i++)Serial0.printf("%02X ",s.bytes[i]);
    Serial0.println();return;
  }
}
void setup(){
  Serial0.begin(cfg::uartBaud);
  screen.init();
  // Display-only G2500 example. Never feed it to live decoding or the SD writer.
  sampleHistory=exampleData(23,4100);
  sampleHistory.savedTicks=sampleHistory.sample[0].stamp/100;
  sampleHistory.isSample=true;
  for(int j=sampleHistory.used-1;j>=0;--j)savedRange.observe(sampleHistory.sample[j]);
  panel::start();
  cardlog::start();
  samples=xQueueCreate(cfg::rxQueue,sizeof(Capture));
  if(!samples)abort();
  rmt_rx_channel_config_t channel={};
  channel.gpio_num=gpio_num_t(cfg::rxPin);channel.clk_src=RMT_CLK_SRC_DEFAULT;
  channel.resolution_hz=cfg::rxHz;channel.mem_block_symbols=cfg::captureSize;
  ESP_ERROR_CHECK(rmt_new_rx_channel(&channel,&rx));
  ESP_ERROR_CHECK(gpio_set_pull_mode(gpio_num_t(cfg::rxPin),GPIO_FLOATING));
  rmt_rx_event_callbacks_t cb={};cb.on_recv_done=received;
  ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(rx,&cb,nullptr));
  timing.signal_range_min_ns=cfg::filterNs;timing.signal_range_max_ns=cfg::idleUs*1000;
  timing.flags.en_partial_rx=true;
  if(!arm())recoverRx();
  Serial0.println("ALDL 160 auto | s table | g gauges | c connection | f flags | b 10s gauge benchmark (offline) | 1/2 preview while waiting | 0 exit");
}
void loop(){
  Capture item;
  if((rxRetry && millis()-retryAt>=cfg::retryMs)||(!rxRetry&&overflow))recoverRx();
  while(!rxRetry&&!overflow&&xQueueReceive(samples,&item,0)){
    if(!item.word){if(!arm()){recoverRx();break;}for(int k=0;k<2;k++){auto &s=candidate[k];bool prev=s.locked;s.gap();if(prev&&!s.locked)profile.invalid(k);}continue;}
    rmt_symbol_word_t sym;sym.val=item.word;
    pulse(sym.level0,sym.duration0,item.endUs-sym.duration1);pulse(sym.level1,sym.duration1,item.endUs);
  }
  unsigned now=millis();
  profile.expire(dash,now);
  static unsigned touchAt=0;
  if(now-touchAt>=cfg::touchPollMs){
    touchAt=now;
    int fingers=panel::contacts();
    static bool marked=false;
    if(fingers==0)marked=false;
    if(fingers==2 && !marked && road.last.len && !dash.stale(now)){
      cardlog::mark(roadTime);marked=true;roadPage=true;dirty=true;
    }
    if(touch.update(fingers)){
      if(benchmark){benchmark=false;demoBytes=0;Serial0.println("Test stopped");}
      if(roadPage){roadPage=false;page=focus::Page::Table;}
      else if(page==focus::Page::Link && road.last.len)roadPage=true;
      else page=focus::next(page);
      dirty=true;
    }
  }
  if(Serial0.available()){
    int c=Serial0.read();
    if(c=='r' && road.last.len){roadPage=true;dirty=true;}
    if(c=='m' && road.last.len && !dash.stale(now)){cardlog::mark(roadTime);roadPage=true;dirty=true;}
    if(c=='s'||c=='f'||c=='g'||c=='c'||c=='0'){
      roadPage=false;
      if(benchmark||c=='0')demoBytes=0;
      benchmark=false;dirty=true;
      if(c!='0')page=c=='f'?focus::Page::Flags:c=='g'?focus::Page::Dials:
                        c=='c'?focus::Page::Link:focus::Page::Table;
    }else if(!dash.used&&(c=='1'||c=='2'||c=='b')){
      demoBytes=c=='1'?20:23;dirty=true;previewRange={};
      benchmark=c=='b';
      if(benchmark){
        page=focus::Page::Dials;
        Serial0.println("TEST synthetic A179 sweep, full gauge redraws");
        started=millis();firstScan=panel::scans;frames=drawUs=submitUs=0;
      }
    }
  }
  if(benchmark&&millis()-started>=cfg::benchmarkMs){
    float seconds=(millis()-started)*.001f;
    uint32_t count=panel::scans-firstScan;
    Serial0.printf("TEST %lu frames, %.2f s, %.2f submissions/s, %.2f VSYNC Hz, render %.2f ms, submit %.2f ms\n",
      (unsigned long)frames,seconds,frames/seconds,count/seconds,drawUs*.001f/frames,submitUs*.001f/frames);
    benchmark=false;demoBytes=0;dirty=true;
  }
  if(!haveHistory&&cardlog::historyReady.load()){
    haveHistory=true;
    savedRange={};
    for(int j=cardlog::history.used-1;j>=0;j--)savedRange.observe(cardlog::history.sample[j]);
    if(!dash.used&&!demoBytes)dirty=true;
  }
  bool fromHistory=!dash.used&&!demoBytes;
  bool link=!roadPage && page==focus::Page::Link;
  static int lastMark=0;
  if(roadPage && lastMark!=cardlog::markState.load()){lastMark=cardlog::markState.load();dirty=true;}
  if((benchmark||dirty||(link&&now-lastFrame>=cfg::linkRefreshMs)||(dash.used&&dash.stale(now)!=lastStale))&&panel::writable()){
    screen.buffer=panel::back;screen.fb=panel::buffers[screen.buffer];
    if(!link)screen.invalidate();
    uint32_t t=micros();
    if(demoBytes){
      preview=exampleData(demoBytes,now);
      if(benchmark){
        int phase=(now-started)%2000;
        float u=(phase<=1000?phase:2000-phase)*.001f;
        for(auto &q:focus::dials)preview.sample[0].v[q.id]=q.lo+(q.hi-q.lo)*u;
      }
      for(int j=3;j>=0;j--)previewRange.observe(preview.sample[j]);
    }
    const Dashboard& data=demoBytes?preview:dash.used?dash:haveHistory?cardlog::history:sampleHistory;
    bool stale=data.stale(now);
    if(roadPage){
      road.paint(screen,stale,lastMark<0?"Bookmark failed - check SD logging":
          lastMark==1?"Saving bookmark":lastMark==2?"Event bookmarked on SD":"Two fingers or serial m to mark a live event");
    }else if(link){
      char sd[80];cardlog::describe(sd,sizeof sd);
      screen.connection(data,profile,now,demoBytes!=0,sd,
                        cardlog::state.load()>cardlog::Writing||cardlog::dropped.load());
    }
    else if(page==focus::Page::Dials)screen.paint(data,now,demoBytes!=0,demoBytes?previewRange:fromHistory?savedRange:liveRange,benchmark);
    else screen.draw(data,page==focus::Page::Flags,now,demoBytes!=0);
    uint32_t drawn=micros();
    if(!link||screen.cache[screen.buffer].changed)panel::present();
    static bool announced=false;
    if(!announced && page==focus::Page::Dials){
      announced=true;
      Serial0.printf("Gauges submitted %s frames=%d RPM=%.0f MPH=%.0f\n",
        data.isSample?"SAMPLE":data.saved()?"SAVED":"LIVE",int(data.used),
        double(data.sample[0].v[RPM]),double(data.sample[0].v[MPH]));
    }
    if(benchmark){drawUs+=drawn-t;submitUs+=micros()-drawn;frames++;}
    lastStale=stale;lastFrame=now;dirty=false;
  }
  delay(benchmark?1:2);
}
