#include "ams.h"
#include "config.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>

namespace spindle {
namespace {
constexpr char Service[] = "89d3502b-0f36-433a-8ef4-c502ad55f8dc";
constexpr char Remote[] = "9b3c81d8-57b1-4a8a-b8df-0e56f7ca51c2";
constexpr char EntityUpdate[] = "2f7cabce-808d-411f-9a0c-bb92ba96c102";
constexpr char Attribute[] = "c6b2f38c-23ab-46d8-a6ab-a3a870bbd5d7";
struct Event {
  uint32_t session, time;
  uint8_t entity, attr, flags;
  char value[TextSize];
};
struct Request { uint32_t session; Action action; };
QueueHandle_t events, snapshots, commands;
NimBLEServer* server;
std::atomic<uint32_t> session{0}, supported{0}, missed{0};
std::atomic<int> handle{-1};
std::atomic<bool> encrypted{false}, changed{false};

class Callbacks final : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& peer) override {
    ++session;
    handle=peer.getConnHandle();
    if (!NimBLEDevice::startSecurity(peer.getConnHandle()))
      Serial.println("[AMS] could not request encryption");
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    encrypted=false;
    handle=-1;
    ++session;
    Serial.printf("[AMS] disconnected (%d), advertising again\n",reason);
  }
  void onAuthenticationComplete(NimBLEConnInfo& peer) override {
    encrypted=peer.isEncrypted();
    if (!peer.isEncrypted()) {
      Serial.println("[AMS] pairing failed, forget Spindle on the phone and pair again");
      server->disconnect(peer);
    }
  }
} callbacks;

using RemoteChar = NimBLERemoteCharacteristic;
void notification(RemoteChar*, uint8_t* bytes, size_t n, bool) {
  if (n<3) return;
  Event e{session.load(),millis(),bytes[0],bytes[1],bytes[2],{}};
  copyText(e.value,bytes+3,n-3);
  if (!xQueueSend(events,&e,0)) ++missed;
}
void available(RemoteChar*, uint8_t* bytes, size_t n, bool) {
  uint32_t mask=0;
  for (size_t i=0; i<n; ++i) if (bytes[i]<32) mask|=1UL<<bytes[i];
  supported=mask;
}

// Only this worker owns remote characteristics or performs blocking GATT
// operations. Never invoke discovery or attribute reads in a host callback.
struct Connection {
  RemoteChar *remote=nullptr, *attr=nullptr;
  bool discover(int id) {
    auto* client=server->getClient(id);
    if (!client) return false;
    auto* gatt=client->getService(NimBLEUUID(uint16_t(0x1801)));
    if (gatt) {
      auto* sc=gatt->getCharacteristic(NimBLEUUID(uint16_t(0x2a05)));
      if (sc && sc->canIndicate())
        sc->subscribe(false,[](RemoteChar*,uint8_t*,size_t,bool){ changed=true; },true);
    }
    auto* ams=client->getService(Service);
    if (!ams) return false;
    auto* updates=ams->getCharacteristic(EntityUpdate);
    remote=ams->getCharacteristic(Remote);
    attr=ams->getCharacteristic(Attribute);
    if (!remote || !updates) return false;
    supported=0;
    if (remote->canNotify() && !remote->subscribe(true,available,true))
      Serial.println("[AMS] command list unavailable");
    uint8_t track[]={2,0,1,2,3}, playback[]={0,1};
    return updates->subscribe(true,notification,true)
        && updates->writeValue(track,sizeof(track),true)
        && updates->writeValue(playback,sizeof(playback),true);
  }
  void complete(Event& e) {
    uint8_t which[]={e.entity,e.attr};
    if (attr && attr->writeValue(which,2,true)) {
      auto full=attr->readValue();
      if (full.size()) {
        copyText(e.value,full.data(),full.size());
        return;
      }
    }
    Serial.printf("[AMS] truncated, attribute read failed (%d/%d)\n",e.entity,e.attr);
  }
  void send(Action a,bool playing) {
    uint8_t code=uint8_t(a);
    uint32_t mask=supported.load();
    if (a==Action::Toggle && mask && !(mask&(1UL<<code))) code=playing ? 1 : 0;
    if ((a==Action::Pause || a==Action::Play) && mask && !(mask&(1UL<<code)) && (mask&(1UL<<2))) {
      if (playing==(a==Action::Play)) return;
      code=uint8_t(Action::Toggle);
    }
    bool ok=remote->writeValue(&code,1,remote->canWrite());
    Serial.printf("[AMS] command %d %s\n",code, ok?"sent":"failed");
  }
};

void worker(void*) {
  Player p;
  Connection connection;
  uint32_t active=0, retry=0, connectedAt=0;
  for (;;) {
    uint32_t now=millis(), current=session.load();
    int id=handle.load();
    bool publish=false;
    if (current!=active || changed.exchange(false) || missed.exchange(0)) {
      connection={}; active=current;
      p=Player{};
      p.link=id<0 ? Link::Waiting : Link::Pairing;
      retry=connectedAt=now;
      publish=true;
    }
    if (id>=0 && !encrypted && now-connectedAt>30000) {
      Serial.println("[AMS] pairing timeout");
      server->disconnect(id);
      connectedAt=now;
    }
    if (id>=0 && encrypted && p.link!=Link::Ready && int32_t(now-retry)>=0) {
      p.link=Link::Discovering;
      xQueueOverwrite(snapshots,&p);
      xQueueReset(events);
      if (connection.discover(id)) {
        Serial.println("[AMS] subscribed to track and playback");
        p.link=Link::Ready;
        publish=true;
      } else {
        Serial.println("[AMS] discovery/subscription failed, retrying in 4 s");
        retry=millis()+4000;
      }
    }
    Request r;
    if (xQueueReceive(commands,&r,0) && r.session==active && session==active && p.link==Link::Ready)
      connection.send(r.action,p.playing);
    Event e;
    if (xQueueReceive(events,&e,pdMS_TO_TICKS(12)) && e.session==active && session==active && p.link==Link::Ready) {
      if (e.flags&1) connection.complete(e);
      if (p.update(e.entity,e.attr,e.value,e.time)) publish=true;
      else Serial.printf("[AMS] ignored malformed attribute %d/%d\n",e.entity,e.attr);
    }
    if (publish && session==active) xQueueOverwrite(snapshots,&p);
  }
}
}

bool startAms() {
  events=xQueueCreate(16,sizeof(Event));
  snapshots=xQueueCreate(1,sizeof(Player));
  commands=xQueueCreate(8,sizeof(Request));
  if (!events || !snapshots || !commands || !NimBLEDevice::init(SPINDLE_NAME)) return false;
  NimBLEDevice::setSecurityAuth(true,false,true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  server=NimBLEDevice::createServer();
  if (!server) return false;
  server->setCallbacks(&callbacks,false);
  server->advertiseOnDisconnect(true);
  if (!server->start()) return false;
  auto* adv=NimBLEDevice::getAdvertising();
  NimBLEAdvertisementData ad, scan;
  // iOS is the central and GATT server. Solicit its AMS service (AD 0x15).
  uint8_t solicitation[18]={17,0x15};
  NimBLEUUID uuid(Service);
  memcpy(solicitation+2,uuid.getValue(),16);
  ad.setFlags(0x06);
  if (!ad.addData(solicitation,18)) return false;
  if (strlen(SPINDLE_NAME)<=8) ad.setName(SPINDLE_NAME);
  scan.setName(SPINDLE_NAME);
  adv->enableScanResponse(true);
  if (!adv->setAdvertisementData(ad) || !adv->setScanResponseData(scan)) return false;
  if (xTaskCreatePinnedToCore(worker,"AMS",7168,nullptr,3,nullptr,0)!=pdPASS) return false;
  Serial.printf("[AMS] advertising %s\n",SPINDLE_NAME);
  return adv->start();
}
bool pollAms(Player& p) { return snapshots && xQueueReceive(snapshots,&p,0)==pdTRUE; }
void sendAms(Action a) {
  Request r{session.load(),a};
  if (!commands || !xQueueSend(commands,&r,0)) Serial.println("[AMS] command queue unavailable");
}
}
