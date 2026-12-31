#pragma once
#include <Wire.h>
#include "ClusterConfig.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_panel_ops.h"
// Waveshare LCD-7 RGB timing and CH422G reset sequence from the supplied examples.
namespace panel {
static esp_lcd_panel_handle_t lcd;
static uint8_t gt;
static volatile uint32_t scans;
static bool IRAM_ATTR syncCount(esp_lcd_panel_handle_t,const esp_lcd_rgb_panel_event_data_t*,void*){
  ++scans;
  return false;
}
static constexpr int W=cfg::stride,H=cfg::panelHeight;
static uint16_t *physical[2],*buffers[2];
static volatile uint32_t completed;
static uint32_t submitted;
static unsigned back=1;
static bool pending=false;
static bool IRAM_ATTR frameDone(esp_lcd_panel_handle_t,const esp_lcd_rgb_panel_event_data_t*,void*){
  ++completed;
  return false;
}
static bool writable(){
  if(pending&&completed!=submitted)pending=false;
  return !pending;
}
static void present(){
  // Bounce-buffer driver latches the chosen buffer before its frame-done ISR.
  ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(lcd,0,0,W,H,physical[back]));
  submitted=completed;pending=true;back^=1;
}
static uint8_t outputState=0xff;
static bool write8(uint8_t a,uint8_t v){
#if OBD_LCD7B
  Wire.beginTransmission(0x24); Wire.write((uint8_t)(a==cfg::expanderMode?2:3)); Wire.write(v);
#else
  Wire.beginTransmission(a);Wire.write(v);
#endif
  return Wire.endTransmission()==0;
}
static bool setOutputs(uint8_t bits){
  outputState=bits;
  return write8(cfg::outputs,bits);
}
#if !OBD_LCD7B
static void probe(){
  gt=0;
  for(uint8_t a:cfg::touchAddress){
    Wire.beginTransmission(a);if(!Wire.endTransmission()){gt=a;break;}
  }
  if(gt){
    Wire.beginTransmission(gt);Wire.write(0x81);Wire.write(0x40);
    if(!Wire.endTransmission(false)&&Wire.requestFrom(gt,(size_t)10)==10){
      uint8_t info[10];Wire.readBytes(info,10);
      Serial0.printf("Touch %.4s %u x %u\n",(char*)info,info[6]+256u*info[7],info[8]+256u*info[9]);
    }
  }
  Serial0.printf("GT911 address 0x%02X\n",gt);
}
#endif
static void start(){
  if(!psramFound()){Serial0.println("Enable OPI PSRAM");abort();}
  Wire.begin(cfg::sda,cfg::scl,cfg::i2cHz);
#if OBD_LCD7B
  bool modeOK=write8(cfg::expanderMode,0xff);
  bool backlightOK=setOutputs(0xff);
  Serial0.printf("LCD-7B IO mode=%d outputs=%d\n",modeOK,backlightOK);
#else
  pinMode(cfg::touchInt,OUTPUT);digitalWrite(cfg::touchInt,LOW);
  write8(cfg::expanderMode,1);setOutputs(0xf1);delay(cfg::resetHoldMs);
  setOutputs(0xfb);delay(cfg::resetSettleMs);pinMode(cfg::touchInt,INPUT);
  probe();
#endif
  esp_lcd_rgb_panel_config_t c={};
  c.clk_src=LCD_CLK_SRC_DEFAULT;c.data_width=16;c.bits_per_pixel=16;
  c.num_fbs=2;c.flags.fb_in_psram=1;c.bounce_buffer_size_px=W*cfg::bounceRows;
  c.dma_burst_size=64;
  c.hsync_gpio_num=cfg::hsync;c.vsync_gpio_num=cfg::vsync;c.de_gpio_num=cfg::de;c.pclk_gpio_num=cfg::pclk;c.disp_gpio_num=-1;
  memcpy(c.data_gpio_nums,cfg::rgbPins,sizeof cfg::rgbPins);
  auto &t=c.timings;
#if OBD_LCD7B
  t.pclk_hz=30000000;t.h_res=W;t.v_res=H;t.flags.pclk_active_neg=1;
  t.hsync_pulse_width=162;t.hsync_back_porch=152;t.hsync_front_porch=48;
  t.vsync_pulse_width=45;t.vsync_back_porch=13;t.vsync_front_porch=3;
#else
  t.pclk_hz=cfg::pixelHz;t.h_res=cfg::width;t.v_res=cfg::height;t.flags.pclk_active_neg=1;
  t.hsync_pulse_width=t.vsync_pulse_width=cfg::syncWidth;
  t.hsync_front_porch=t.hsync_back_porch=t.vsync_back_porch=t.vsync_front_porch=cfg::porch;
#endif
  ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&c,&lcd));
  esp_lcd_rgb_panel_event_callbacks_t callbacks={};
  callbacks.on_vsync=syncCount;callbacks.on_frame_buf_complete=frameDone;
  ESP_ERROR_CHECK(esp_lcd_rgb_panel_register_event_callbacks(lcd,&callbacks,nullptr));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(lcd));ESP_ERROR_CHECK(esp_lcd_panel_init(lcd));
  void *a=nullptr,*b=nullptr;
  ESP_ERROR_CHECK(esp_lcd_rgb_panel_get_frame_buffer(lcd,2,&a,&b));
  physical[0]=(uint16_t*)a;physical[1]=(uint16_t*)b;
  for(int i=0;i<2;i++){
    memset(physical[i],0,W*H*sizeof(uint16_t));
    buffers[i]=physical[i]+((H-cfg::height)/2)*W+(W-cfg::width)/2;
  }
  setOutputs(0xff);
  delay(150);
  Serial0.printf("LCD %dx%d VSYNC count %lu\n",W,H,(unsigned long)scans);
}
#if OBD_LCD7B
static int contacts(){return 0;}
#else
// -1 = no new report. A held touch is released only by a fresh zero-contact report.
static int contacts(){
  static unsigned errors=0,at=0,stage=0;
  unsigned now=millis();
  if(!gt){
    // Only toggle touch reset. Keep the SD chip select and LCD lines unchanged.
    if(stage==0&&now-at>=cfg::reprobeMs){
      pinMode(cfg::touchInt,OUTPUT);digitalWrite(cfg::touchInt,LOW);
      write8(cfg::expanderMode,1);setOutputs(outputState&~cfg::touchReset);
      at=now;stage=1;
    }else if(stage==1&&now-at>=cfg::resetHoldMs){
      setOutputs(outputState|cfg::touchReset);at=now;stage=2;
    }else if(stage==2&&now-at>=cfg::resetSettleMs){
      pinMode(cfg::touchInt,INPUT);probe();stage=0;errors=0;at=now;
      if(gt)return 0;
    }
    return -1;
  }
  auto failed=[&](){
    if(++errors>=cfg::touchFailures){gt=0;at=now;}
    return -1;
  };
  Wire.beginTransmission(gt);Wire.write(0x81);Wire.write(0x4e);
  if(Wire.endTransmission(false)||Wire.requestFrom(gt,(size_t)1)!=1)return failed();
  int s=Wire.read();
  if(!(s&128)){errors=0;return -1;}
  Wire.beginTransmission(gt);Wire.write(0x81);Wire.write(0x4e);Wire.write(0);
  if(Wire.endTransmission())return failed();
  errors=0;
  return s&15;
}
#endif
}
