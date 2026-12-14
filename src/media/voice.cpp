#include "voice.h"
#include <Arduino.h>
#include <atomic>
#include <driver/i2s_std.h>
#include <esp_partition.h>
#include <mbedtls/sha256.h>
#include <esp_mn_models.h>
#include <esp_mn_speech_commands.h>
#include <esp_wn_models.h>
#include <model_path.h>

namespace spindle {
namespace {
// The English phonemes follow the ESP_SR generator. The four backlight
// phrases and "play music" match Waveshare LVGL_Arduino/MIC_MSM.cpp.
struct Phrase { Action action; const char* sounds; };
constexpr Phrase phrases[]={
  {Action::LightOn,"TkN nN jc BaKLiT"},
  {Action::LightOff,"TkN eF jc BaKLiT"},
  {Action::Brightest,"BaKLiT gZ BRiTcST"},
  {Action::Darkest,"BaKLiT gZ DnRKcST"},
  {Action::Play,"PLd MYoZgK"},
  {Action::Pause,"PeZ MYoZgK"},
  {Action::Pause,"PeZ PLdBaK"},
  {Action::Next,"NfKST Sel"},
  {Action::Previous,"PRmVmcS Sel"},
  {Action::Theme,"pdNq vmM"}
};
std::atomic<Voice> state{Voice::Off};
std::atomic<Action> command{Action::None};
std::atomic<bool> enabled{false};
TaskHandle_t task=nullptr;
constexpr int MaxSamples=1024;

bool validPartition() {
  auto part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"model");
  constexpr size_t bytes=2468362;
  if (!part || part->size<bytes) return false;
  const void *data=nullptr;
  esp_partition_mmap_handle_t handle;
  if (esp_partition_mmap(part,0,bytes,ESP_PARTITION_MMAP_DATA,&data,&handle)!=ESP_OK) return false;
  const uint8_t expected[]={0x2b,0xb8,0x81,0xde,0x05,0x11,0xad,0x2c,0xce,0x5b,0x19,0xd1,0x09,0x97,0x35,0x10,
    0x75,0xb7,0x3f,0x9f,0x55,0x27,0xd6,0xdb,0x5a,0x98,0xbb,0x44,0xf1,0x25,0x84,0x97};
  unsigned char hash[32];
  bool match=mbedtls_sha256((const unsigned char*)data,bytes,hash,0)==0 &&
             !memcmp(hash,expected,sizeof(hash));
  esp_partition_munmap(handle);
  return match;
}

// No audio is stored or transmitted. Models stay resident after a successful
// activation. Turning voice off closes I2S and zeroes both input buffers.
struct Engine {
  srmodel_list_t* models=nullptr;
  const esp_wn_iface_t* wn=nullptr;
  esp_mn_iface_t* mn=nullptr;
  model_iface_data_t *wake=nullptr,*recognizer=nullptr;
  i2s_chan_handle_t rx=nullptr;
  int wakeSize=0,phraseSize=0;
  int16_t *audio=nullptr,*mono=nullptr;
  bool registered=false,loaded=false,running=false;

  void unload() {
    if (registered) esp_mn_commands_free();
    if (recognizer) mn->destroy(recognizer);
    if (wake) wn->destroy(wake);
    if (models) esp_srmodel_deinit(models);
    free(audio);
    *this=Engine{};
  }
  const char* load() {
    if (loaded) return nullptr;
    if (!validPartition()) return "model missing or incorrect, use full USB Upload";
    if (ESP.getFreePsram()<3000000 || heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<76000)
      return "low memory, retry after cover download";
    models=esp_srmodel_init("model");
    if (!models) return "model mapping failed";
    char* w=esp_srmodel_filter(models,ESP_WN_PREFIX,"hiesp");
    char* m=esp_srmodel_filter(models,ESP_MN_PREFIX,ESP_MN_ENGLISH);
    if (!w || !m || !(wn=esp_wn_handle_from_name(w)) || !(mn=esp_mn_handle_from_name(m)))
      return "missing English WakeNet or MultiNet";
    Serial.printf("[voice] loading %s + %s, PSRAM=%u\n",w,m,ESP.getFreePsram());
    wake=wn->create(w,DET_MODE_90);
    if (!wake) return "WakeNet allocation failed";
    recognizer=mn->create(m,5760);
    if (!recognizer) return "MultiNet allocation failed";
    if (esp_mn_commands_alloc(mn,recognizer)!=ESP_OK) return "command allocation failed";
    registered=true;
    for (size_t i=0;i<sizeof(phrases)/sizeof(phrases[0]);++i)
      if (esp_mn_commands_add(i+1,phrases[i].sounds)!=ESP_OK) return "command rejected";
    auto bad=esp_mn_commands_update();
    if (bad && bad->num) return "command phoneme error";
    wakeSize=wn->get_samp_chunksize(wake);
    phraseSize=mn->get_samp_chunksize(recognizer);
    if (wakeSize<=0 || wakeSize>MaxSamples || phraseSize<=0 || phraseSize>MaxSamples ||
        wn->get_samp_rate(wake)!=16000 || mn->get_samp_rate(recognizer)!=16000)
      return "unexpected audio format";
    audio=(int16_t*)ps_calloc(3*MaxSamples,sizeof(int16_t));
    if (!audio) return "no audio memory";
    mono=audio+2*MaxSamples;
    // Exercise the two inference paths with silence before starting I2S.
    wn->detect(wake,mono);
    mn->detect(recognizer,mono);
    Serial.printf("[voice] models ready, chunks %d/%d, PSRAM=%u internal=%u\n",
      wakeSize,phraseSize,ESP.getFreePsram(),unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
    loaded=true;
    return nullptr;
  }
  bool openMic() {
    i2s_chan_config_t ch=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
    ch.dma_desc_num=5;
    ch.dma_frame_num=256;
    if (i2s_new_channel(&ch,nullptr,&rx)!=ESP_OK) return false;
    i2s_std_config_t cfg{};
    cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);
    cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk=I2S_GPIO_UNUSED;
    cfg.gpio_cfg.bclk=GPIO_NUM_15;
    cfg.gpio_cfg.ws=GPIO_NUM_2;
    cfg.gpio_cfg.dout=I2S_GPIO_UNUSED;
    cfg.gpio_cfg.din=GPIO_NUM_39;
    running=i2s_channel_init_std_mode(rx,&cfg)==ESP_OK && i2s_channel_enable(rx)==ESP_OK;
    return running;
  }
  void stopMic() {
    if (running) i2s_channel_disable(rx);
    if (rx) i2s_del_channel(rx);
    rx=nullptr; running=false;
    if (audio) memset(audio,0,3*MaxSamples*sizeof(int16_t));
    if (loaded) {
      if (wn->clean) wn->clean(wake);
      if (mn->clean) mn->clean(recognizer);
    }
  }
  bool listen() {
    if (!openMic()) return false;
    state=Voice::Armed;
    Serial.println("[voice] local microphone on, say Hi ESP");
    bool awake=false;
    uint32_t began=0;
    while (enabled) {
      int n=awake?phraseSize:wakeSize;
      size_t got=0;
      if (i2s_channel_read(rx,audio,n*4,&got,250)!=ESP_OK || got!=n*4) return false;
      if (!enabled) break;
      // The onboard digital mic drives one side of the stereo frame.
      int energy[2]={};
      for (int j=0;j<n*2;++j) energy[j&1]+=abs(int(audio[j]));
      int channel=energy[1]>energy[0];
      for (int i=0;i<n;++i) mono[i]=int16_t(std::clamp(3*int(audio[i*2+channel]),-32768,32767));
      if (!awake) {
        if (wn->detect(wake,mono)!=WAKENET_DETECTED) continue;
        if (mn->clean) mn->clean(recognizer);
        began=millis();
        awake=true; state=Voice::Listening;
        Serial.println("[voice] listening for one command");
        continue;
      }
      auto result=mn->detect(recognizer,mono);
      if (result==ESP_MN_STATE_DETECTING && millis()-began<6100) continue;
      if (result==ESP_MN_STATE_DETECTED) {
        auto r=mn->get_results(recognizer);
        if (r && r->num>0 && enabled) {
          int i=r->command_id[0]-1;
          if (i>=0 && i<int(sizeof(phrases)/sizeof(phrases[0]))) {
            command=phrases[i].action;
            Serial.printf("[voice] command %d\n",i+1);
          }
        }
      } else Serial.println("[voice] timeout");
      if (wn->clean) wn->clean(wake);
      awake=false; state=Voice::Armed;
    }
    return true;
  }
};

void run(void*) {
  Engine engine;
  for (;;) {
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    const char* error=engine.load();
    if (error) engine.unload();
    else if (enabled && !engine.listen()) error="I2S start or read failed";
    engine.stopMic();
    enabled=false;
    if (error) Serial.printf("[voice] %s\n",error);
    Serial.println("[voice] microphone off");
    state=error ? Voice::Failed : Voice::Off;
  }
}
}
void toggleVoice() {
  if (state==Voice::Starting) return;
  if (state==Voice::Armed || state==Voice::Listening) {
    enabled=false;
    command=Action::None;
    return;
  }
  state=Voice::Starting;
  if (!task && xTaskCreatePinnedToCore(run,"voice",10240,nullptr,2,&task,0)!=pdPASS) {
    state=Voice::Failed;
    Serial.println("[voice] no task memory");
    return;
  }
  enabled=true;
  xTaskNotifyGive(task);
}
Voice voiceState() { return state.load(); }
Action takeSpeech() {
  Action a=command.exchange(Action::None);
  return enabled ? a : Action::None;
}
}
