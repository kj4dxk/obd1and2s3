// Waveshare ESP32-S3-Touch-LCD-7, J8 AD pin 3. Receive only.
// Use the USB-to-UART port (CH343) at 115200. No analogRead on GPIO6.
#include <Arduino.h>
#include "driver/rmt_rx.h"
#include "driver/gpio.h"
#include "Aldl160.h"

static bool inverted=false; // true for an electrically inverted stream
static rmt_channel_handle_t rx;
static rmt_receive_config_t timing;
static rmt_symbol_word_t capture[48];
static QueueHandle_t samples;
static volatile bool overflow=false;
static Aldl160 decoder;
static unsigned count=0;
static bool synced=false;

static bool received(rmt_channel_handle_t, const rmt_rx_done_event_data_t *e, void *) {
  BaseType_t wake=pdFALSE;
  for (size_t i=0; i<e->num_symbols; ++i) {
    uint32_t word=e->received_symbols[i].val;
    if (word && !xQueueSendFromISR(samples,&word,&wake)) overflow=true;
  }
  if (e->flags.is_last) {
    uint32_t end=0;
    if (!xQueueSendFromISR(samples,&end,&wake)) overflow=true;
  }
  return wake==pdTRUE;
}
static void arm() {
  ESP_ERROR_CHECK(rmt_receive(rx,capture,sizeof(capture),&timing));
}
static void pulse(bool high, unsigned us) {
  int event=decoder.run(high != inverted,us);
  if (event==Aldl160::SYNC) {
    Serial0.print("\r\nSYNC ");
    count=0; synced=true;
  } else if (event>=0) {
    Serial0.printf("%02X ",event);
    ++count;
  } else if (event==Aldl160::BAD) {
    Serial0.println("[timing error, resync]");
    synced=false;
  }
}
void setup() {
  Serial0.begin(115200);
  samples=xQueueCreate(256,sizeof(uint32_t));
  if (!samples) abort();
  rmt_rx_channel_config_t cfg={};
  cfg.gpio_num=GPIO_NUM_6;
  cfg.clk_src=RMT_CLK_SRC_DEFAULT;
  cfg.resolution_hz=1000000;
  cfg.mem_block_symbols=48;
  ESP_ERROR_CHECK(rmt_new_rx_channel(&cfg,&rx));
  ESP_ERROR_CHECK(gpio_set_pull_mode(GPIO_NUM_6,GPIO_FLOATING));
  rmt_rx_event_callbacks_t cb={};
  cb.on_recv_done=received;
  ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(rx,&cb,nullptr));
  ESP_ERROR_CHECK(rmt_enable(rx));
  timing.signal_range_min_ns=1000;
  timing.signal_range_max_ns=12000000;
  timing.flags.en_partial_rx=true; // keep receiving across RMT memory boundaries
  arm();
  Serial0.println("ALDL 160 | GPIO6 RMT | waiting for sync | i toggles polarity");
}
void loop() {
  if (Serial0.available() && Serial0.read()=='i') {
    inverted=!inverted;
    decoder.reset(); synced=false;
    Serial0.printf("\r\nLong %s pulse = 1, seeking sync\r\n",inverted?"LOW":"HIGH");
  }
  uint32_t word;
  if (!xQueueReceive(samples,&word,pdMS_TO_TICKS(250))) return;
  if (overflow) {
    Serial0.println("RX overflow - restarting");
    delay(50); ESP.restart();
  }
  if (!word) {
    arm();
    if (synced) Serial0.printf("[%u bytes before idle]\r\n",count);
    decoder.reset(); synced=false;
    return;
  }
  rmt_symbol_word_t s;
  s.val=word;
  pulse(s.level0,s.duration0);
  pulse(s.level1,s.duration1);
}
