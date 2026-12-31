#pragma once
#include <stdint.h>
#if __has_include("VehicleLocal.h")
#include "VehicleLocal.h"
#endif
#ifndef OBD_VAN_VIN
#define OBD_VAN_VIN "Undocumented"
#endif
namespace cfg {
// The dashboard uses an 800 x 480 viewport on either physical panel.
#ifndef OBD_LCD7B
#define OBD_LCD7B 0
#endif
constexpr int width=800,height=480,pixelHz=16000000,porch=8,syncWidth=4,bounceRows=10;
constexpr int stride=OBD_LCD7B?1024:width, panelHeight=OBD_LCD7B?600:height;
constexpr int hsync=46,vsync=3,de=5,pclk=7;
constexpr int rgbPins[]={14,38,18,17,10,39,0,45,48,47,21,1,2,42,41,40};
constexpr int sda=8,scl=9,touchInt=4,i2cHz=400000;
constexpr uint8_t expanderMode=0x24,outputs=0x38,touchReset=2,sdSelect=16;
constexpr uint8_t touchAddress[]={0x5d,0x14};
constexpr unsigned resetHoldMs=105,resetSettleMs=210;
constexpr unsigned touchPollMs=16,reprobeMs=2000,touchFailures=3,linkRefreshMs=250;
constexpr int mosi=11,miso=13,clk=12,cardKHz=4000,cardQueue=64;
constexpr int rxPin=6,baud=160,uartBaud=115200,captureSize=48,rxQueue=512;
constexpr unsigned rxHz=1000000,idleUs=12000,filterNs=1000,retryMs=500;
constexpr unsigned staleMs=5000,bitMin=5000,bitMax=7500;
constexpr unsigned pulseMin=150,zeroMax=1500,oneMin=2300,pulseMax=6150;
constexpr unsigned rateWindow=8,benchmarkMs=10000;
static_assert(rxHz==1000000,"Pulse widths must be in microseconds");
static_assert(width==800&&height==480,"Fixed 800 x 480 layout");
struct Vehicle {
  const char *name,*vin,*ecm,*mask,*win,*stream;
  int coolLow,coolHigh;
  float voltLow,voltHigh;
  int rpmWarning;
};
constexpr Vehicle pickup={"1991 GMC C1500 2WD","Undocumented","1227747  (provisional)",
 "$42  (unverified)","1227747","A058",185,221,13.5f,14.5f,0};
constexpr Vehicle van={"1992 GMC G2500 Vandura",OBD_VAN_VIN,"16146299  (unverified)",
 "$99  (unverified)","16144288","A179",196,222,13.8f,14.2f,4000};
constexpr const char* engine="5.7 L L05 V8 TBI";
constexpr const char* transmission="700R4 automatic";
inline const Vehicle& vehicle(int len){return len==20?pickup:van;}
}

