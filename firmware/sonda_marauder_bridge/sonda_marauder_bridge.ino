// Sonda BLE5 bridge for ESP32-C5 / Marauder Mini v3.
// This image replaces the Marauder UI while installed. Restore the flash backup
// to return to the stock firmware. It never connects to advertisers.
#include <Arduino.h>
#include <NimBLEDevice.h>

static NimBLEScan* scanner = nullptr;
static bool scanning = false;

static uint16_t crc16(const String& body) {
  uint16_t crc = 0xffff;
  for(size_t i = 0; i < body.length(); i++) {
    crc ^= (uint16_t)(uint8_t)body[i] << 8;
    for(unsigned bit = 0; bit < 8; bit++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

static void appendHex(String& body, uint32_t value, unsigned digits) {
  static const char hex[] = "0123456789ABCDEF";
  for(int shift = (int)(digits - 1) * 4; shift >= 0; shift -= 4)
    body += hex[(value >> shift) & 15];
}

class SondaCallbacks: public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* device) override {
    if(!scanning) return;
    const auto& payload = device->getPayload();
    const size_t original = payload.size();
    const size_t copied = original > 255 ? 255 : original;
    const uint8_t flags = (device->isLegacyAdvertisement() ? 1 : 0) |
                          (device->isConnectable() ? 2 : 0) |
                          (device->isScannable() ? 4 : 0);
    uint8_t sid = 0xff, primary = 0, secondary = 0, status = original > 255 ? 2 : 0;
#if CONFIG_BT_NIMBLE_EXT_ADV
    sid = device->getSetId();
    primary = device->getPrimaryPhy();
    secondary = device->getSecondaryPhy();
    if(status != 2) status = device->getDataStatus();
#endif
    if(status > 2) status = 2;
    String body = "SB1,";
    body.reserve(640);
    appendHex(body, flags, 2); body += ',';
    String mac = device->getAddress().toString().c_str();
    for(size_t i = 0; i < mac.length(); i++) if(mac[i] != ':') body += (char)toupper(mac[i]);
    body += ',';
    appendHex(body, device->getAddressType(), 2); body += ',';
    appendHex(body, sid, 2); body += ',';
    appendHex(body, primary, 2); body += ',';
    appendHex(body, secondary, 2); body += ',';
    appendHex(body, device->haveTXPower() ? (uint8_t)device->getTXPower() : 0x7f, 2); body += ',';
    appendHex(body, (uint8_t)device->getRSSI(), 2); body += ',';
    appendHex(body, status, 2); body += ',';
    appendHex(body, original > 65535 ? 65535 : original, 4); body += ',';
    appendHex(body, copied, 4); body += ',';
    for(size_t i = 0; i < copied; i++) appendHex(body, payload[i], 2);
    const uint16_t crc = crc16(body);
    body += '*'; appendHex(body, crc, 4);
    Serial.println(body);
  }
};
static SondaCallbacks callbacks;

void setup() {
  Serial.begin(115200);
  NimBLEDevice::init("");
  scanner = NimBLEDevice::getScan();
  scanner->setScanCallbacks(&callbacks, false);
  scanner->setActiveScan(false);
  scanner->setInterval(96);
  scanner->setWindow(48);
  scanner->setMaxResults(0);
#if CONFIG_BT_NIMBLE_EXT_ADV
  scanner->setPhy(NimBLEScan::SCAN_ALL);
#endif
  Serial.println("SB1,BOOT");
}

void loop() {
  if(!Serial.available()) { delay(10); return; }
  String command = Serial.readStringUntil('\n');
  command.trim();
  if(command == "sondable") {
    if(!scanning) {
      scanning = scanner->start(0, false, true);
    }
    Serial.println(scanning ? "SB1,READY" : "SB1,ERROR");
  } else if(command == "stopscan") {
    scanning = false;
    scanner->stop();
    Serial.println("SB1,STOPPED");
  } else if(command == "info") {
    Serial.println("Sonda BLE5 bridge; ESP32-C5; SB1; scan only");
  }
}
