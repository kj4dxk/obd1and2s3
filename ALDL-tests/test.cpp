#include "../ALDL160/Aldl160.h"
#include <stdio.h>
#include <assert.h>
Aldl160 d;
unsigned n=0;
int bit(int b,bool jitter=false) {
  unsigned period=6250;
  unsigned h=b?5250:500;
  if(jitter){period=6000+(n*199)%501;h=b?4000+(n*137)%1501:300+(n*97)%900;}
  ++n;
  int event=d.run(true,h);
  assert(d.run(false,period-h)==Aldl160::NONE);
  return event;
}
void sync9() {
  for(int j=0;j<8;j++)assert(bit(1)==-1);
  assert(bit(1)==Aldl160::SYNC);
}
void data(unsigned x,bool jitter) {
  assert(bit(0,jitter)==-1);
  for(int j=7;j>=0;j--)assert(bit((x>>j)&1,jitter)==(j?-1:int(x)));
}
// Replay alternating level-duration pairs across continuous frames.
void replay(bool inverted, bool shifted) {
  d.reset();
  uint32_t word=0;
  int halves=0, bytes=0, syncs=0;
  auto feed=[&](bool high, unsigned length){
    uint32_t half=length|((high!=inverted)?0x8000:0);
    if(!(halves++%2)){word=half;return;}
    word|=half<<16;
    for(int offset=0;offset<=16;offset+=16){
      unsigned part=word>>offset;
      int e=d.run(bool(part&0x8000)!=inverted,part&0x7fff);
      if(e==Aldl160::SYNC)++syncs;
      if(e>=0){assert(e==(bytes%25)*7);++bytes;}
      assert(e!=Aldl160::BAD);
    }
  };
  if(shifted) feed(false,3000);
  for(int frame=0;frame<4;frame++){
    for(int i=-9;i<225;i++){
      bool one=i<0 || (i%9 && ((i/9*7) & (1<<(8-i%9))));
      feed(true,one?5250:500); feed(false,one?1000:5750);
    }
  }
  if(shifted)feed(false,0);
  assert(syncs==4 && bytes==100);
}
int main() {
  for(int a=0;a<4;a++)replay(a&1,a&2);
  puts("PASS packed RMT pairs both polarities and both half-word alignments");
  d.reset();
  // Independent published 20 0F example, leading zero start per byte.
  sync9();
  const char* stream="000100000000001111";
  for(int i=0;i<18;i++)assert(bit(stream[i]-'0')==(i==8?32:i==17?15:-1));
  puts("PASS 20 0F published bit pattern");
  for(int k=0;k<2;k++) {
    sync9();
    for(unsigned x=0;x<256;x++) data(x,k);
  }
  puts("PASS all 256 bytes, nominal and varied timing, continuous sync");
  sync9();
  for(int i=0;i<25;i++)data(i*7,true);
  d.reset();sync9();data(0x96,false);
  assert(d.run(true,1900)==Aldl160::BAD);
  sync9();data(0x69,false);
  assert(d.run(true,500)==-1);
  assert(d.run(false,100)==Aldl160::BAD);
  sync9();data(0xa5,false);
  puts("PASS 25 bytes, idle, ambiguous width, bad period, resynchronization");
}
