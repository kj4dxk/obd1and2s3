#pragma once
#include "LogStore.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include <dirent.h>
#include <atomic>

namespace cardlog {
enum State { Checking, Ready, Writing, NoCard, ReadError, WriteError, Disabled };
static std::atomic<State> state{Checking};
static std::atomic<unsigned> saved{0},dropped{0};
static QueueHandle_t queue;
static std::atomic<int> markState{0};
static void mark(int64_t ms){
  Record request{};
  request.ms=ms;
  markState=1;
  if(state.load()!=Writing || !xQueueSend(queue,&request,0))markState=-1;
}
static Store store("/sd/ALDL");
// Written once by the SD task, then published read-only to the display.
static Dashboard history;
static std::atomic<bool> historyReady{false};

static void writer(void*){
  spi_bus_config_t bus{};
  bus.mosi_io_num=cfg::mosi;bus.miso_io_num=cfg::miso;bus.sclk_io_num=cfg::clk;
  bus.quadwp_io_num=bus.quadhd_io_num=-1;
  bus.max_transfer_sz=4096;
  sdmmc_host_t host=SDSPI_HOST_DEFAULT();
  host.max_freq_khz=cfg::cardKHz;
  sdspi_device_config_t device=SDSPI_DEVICE_CONFIG_DEFAULT();
  device.host_id=(spi_host_device_t)host.slot;
  // Waveshare uses CH422G EXIO4 for CS. This SPI bus is dedicated to the socket.
  device.gpio_cs=SDSPI_SLOT_NO_CS;
  esp_vfs_fat_sdmmc_mount_config_t cfg{};
  cfg.format_if_mount_failed=false;cfg.max_files=4;
  sdmmc_card_t *card=nullptr;
  esp_err_t err=spi_bus_initialize(device.host_id,&bus,SPI_DMA_CH_AUTO);
  if(err==ESP_OK)err=esp_vfs_fat_sdspi_mount("/sd",&host,&device,&cfg,&card);
  if(err!=ESP_OK){
    Serial0.printf("SD mount failed %s\n",esp_err_to_name(err));
    state=NoCard;
  }else{
    bool ok=mkdir(store.folder,0777)==0||errno==EEXIST;
    DIR *dir=ok?opendir(store.folder):nullptr;
    if(!dir)ok=false;
    while(ok){
      errno=0;dirent *entry=readdir(dir);
      if(!entry){ok=errno==0;break;}
      if(!store.inspect(entry->d_name))ok=false;
    }
    if(dir)closedir(dir);
    if(store.restore(history))historyReady.store(true);
    if(!ok)state=ReadError;
    else {
      Serial0.printf("SD ready, last timestamp in tenths %lld\n",(long long)store.latest);
      state=Ready;
      Record r{};
      while(xQueueReceive(queue,&r,portMAX_DELAY)==pdTRUE){
        if(!r.n){markState=store.bookmark(r.ms)?2:-1;continue;}
        if(!store.append(r)){
          Serial0.printf("SD write stopped, errno %d\n",errno);
          state=WriteError;store.closeLog();break;
        }
        ++saved;state=Writing;
      }
    }
  }
  vTaskDelete(nullptr);
}
static void start(){
  // Preserve LCD, backlight, touch reset and USB configuration from panel::start.
  if(!panel::setOutputs(panel::outputState & ~cfg::sdSelect)){state=Disabled;return;}
  queue=xQueueCreate(cfg::cardQueue,sizeof(Record));
  if(!queue||xTaskCreate(writer,"ALDL SD",12288,nullptr,1,nullptr)!=pdPASS)state=Disabled;
}
static void submit(const Reading& sample,int64_t ms){
  if(state.load()>Writing)return;
  Record r{};r.n=sample.len;r.ms=ms;memcpy(r.raw,sample.raw,r.n);
  if(!xQueueSend(queue,&r,0))++dropped;
}
static void describe(char* text,size_t size){
  const char *labels[]={"SD checking","SD ready","SD logging","SD absent or mount failed",
                        "SD read failed","SD write failed","SD unavailable"};
  auto status=state.load();
  if(dropped.load())snprintf(text,size,"%s   /   %u saved, %u dropped",labels[status],saved.load(),dropped.load());
  else if(status==Writing)snprintf(text,size,"SD logging   /   %u frames saved",saved.load());
  else snprintf(text,size,"%s",labels[status]);
}
}

