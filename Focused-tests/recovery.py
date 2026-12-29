"""Exercise actual Arduino recovery functions on a host with fake hardware."""
import subprocess,sys,tempfile
from pathlib import Path
folder=Path(__file__).resolve().parent
src=folder.parent/'Focused'
panel=(src/'Panel.h').read_text()
ino=(src/'Focused.ino').read_text()
def section(text,a,b): return text[text.index(a):text.index(b,text.index(a))]
mock=r'''
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include "AldlStream.h"
unsigned now=0;
unsigned millis(){return now;}
constexpr int OUTPUT=1,INPUT=0,LOW=0,ESP_OK=0;
void pinMode(int,int){}
void digitalWrite(int,int){}
struct Debug {void printf(const char*,int){} void println(const char*){} }Serial0;
struct FakeWire {
 int addr=0,mask=0;
 bool connected=false;
 void beginTransmission(int x){addr=x;}
 void write(int x){if(addr==cfg::outputs)mask=x;}
 int endTransmission(bool stop=true){return addr==cfg::touchAddress[0]? !connected:addr==cfg::touchAddress[1];}
 int requestFrom(int,int){return 1;}
 int read(){return 129;}
}Wire;
uint8_t gt=0;
int rx=1,capture[48],timing,samples=256;
bool overflow=true,dirty=false,rxEnabled=true,rxRetry=false;
unsigned retryAt=0;
CaptureClock clockRx;
ProfileDetector profile;
Dashboard dash;
AldlStream candidate[2];
int rmt_disable(int){return 0;}
int rmt_enable(int){return 0;}
int rmt_receive(int,int*,int,int*){static int fails=1;return fails-- >0;}
void xQueueReset(int &x){x=0;}
'''
mock+=section(panel,'static uint8_t outputState','static void start()')
mock+=panel[panel.index('static int contacts()'):].rstrip()[:-1]
mock+=section(ino,'static bool arm()','static void pulse(')
mock+=r'''
int main(){
 setOutputs(0xef);now=2100;contacts();assert(Wire.mask==0xed);
 now+=110;contacts();assert(Wire.mask==0xef);
 Wire.connected=true;now+=220;assert(contacts()==0);assert(contacts()==1);
 Wire.connected=false;for(int i=0;i<3;i++)assert(contacts()==-1);
 assert(!gt);now+=2010;contacts();assert(Wire.mask==0xed);
 now+=110;contacts();Wire.connected=true;now+=220;
 assert(contacts()==0&&contacts()==1&&Wire.mask==0xef);
 puts("PASS missing GT911, I2C failure and reconnect with SD selected");
 dash.used=1;profile.accepted=17;profile.selected=123;candidate[0].locked=true;
 recoverRx();assert(rxRetry&&profile.overruns==1&&!overflow&&!samples);
 assert(dash.interrupted&&!profile.selected&&!candidate[0].locked);
 now+=cfg::retryMs;recoverRx();
 assert(!rxRetry&&profile.overruns==1&&profile.accepted==17&&rxEnabled);
 puts("PASS RX overflow, failed rearm and successful retry with counters preserved");
}
'''
with tempfile.TemporaryDirectory(dir=folder) as tmp:
    path=Path(tmp)/'test.cpp'
    path.write_text(mock)
    exe=path.with_suffix('.exe')
    subprocess.run(sys.argv[1:]+['-std=c++17','-I',str(src),str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

