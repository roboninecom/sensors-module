#include "bluetooth.h"
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <string.h>

// Nordic UART Service — the de-facto standard for BLE serial over Web Bluetooth.
// Browser JS:  navigator.bluetooth.requestDevice({ filters: [{ services: [NUS_SERVICE_UUID] }] })
#define NUS_SERVICE_UUID  "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_CHAR_UUID  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"  // browser → device (write)
#define NUS_TX_CHAR_UUID  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"  // device → browser (notify)

// Negotiated ATT MTU minus the 3-byte ATT header.
// Web Bluetooth on Chrome negotiates up to 512; ESP32 matches it.
#define BT_PAYLOAD_SIZE  509

// SPSC ring buffer: BLE task writes (head), main loop reads (tail).
// 4 slots prevents motor requests from being overwritten while the main
// loop is busy inside feetech_master_transact.
#define BT_QUEUE_DEPTH  4

typedef struct {
    uint8_t         data[BT_RX_BUF_SIZE];
    volatile size_t len;
} bt_rx_slot_t;

static BLEServer         *s_server  = nullptr;
static BLECharacteristic *s_tx_char = nullptr;
static bool               s_connected = false;

static bt_rx_slot_t     s_rx_slots[BT_QUEUE_DEPTH];
static volatile uint8_t s_rx_head = 0;   // next write index (BLE task)
static volatile uint8_t s_rx_tail = 0;   // next read index (main loop)

// ---- callbacks ----

class ServerCB : public BLEServerCallbacks {
    void onConnect(BLEServer *) override {
        s_connected = true;
        Serial.println("[bt] client connected");
    }
    void onDisconnect(BLEServer *server) override {
        s_connected = false;
        Serial.println("[bt] client disconnected, restarting advertising");
        server->startAdvertising();
    }
};

class RxCB : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *ch) override {
        uint8_t next = (s_rx_head + 1) % BT_QUEUE_DEPTH;
        if (next == s_rx_tail) return;   // queue full – drop (shouldn't happen in normal use)
        size_t len = ch->getLength();
        if (len > BT_RX_BUF_SIZE) len = BT_RX_BUF_SIZE;
        memcpy(s_rx_slots[s_rx_head].data, ch->getData(), len);
        s_rx_slots[s_rx_head].len = len;
        s_rx_head = next;   // commit after data is written
    }
};

// ---- public API ----

void bluetooth_init(const char *device_name)
{
    BLEDevice::init(device_name);
    BLEDevice::setMTU(512);  // request large MTU; browser will negotiate

    s_server = BLEDevice::createServer();
    s_server->setCallbacks(new ServerCB());

    BLEService *svc = s_server->createService(NUS_SERVICE_UUID);

    s_tx_char = svc->createCharacteristic(NUS_TX_CHAR_UUID,
                                          BLECharacteristic::PROPERTY_NOTIFY);
    s_tx_char->addDescriptor(new BLE2902());

    BLECharacteristic *rx_char = svc->createCharacteristic(
        NUS_RX_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
    rx_char->setCallbacks(new RxCB());

    svc->start();

    BLEAdvertising *adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(NUS_SERVICE_UUID);
    adv->setScanResponse(true);
    adv->setMinPreferred(0x06);
    BLEDevice::startAdvertising();

    Serial.printf("[bt] advertising as \"%s\"\n", device_name);
}

bool bluetooth_connected(void)
{
    return s_connected;
}

void bluetooth_send(const uint8_t *data, size_t len)
{
    if (!s_connected || !s_tx_char)
        return;

    size_t offset = 0;
    while (offset < len) {
        size_t chunk = len - offset;
        if (chunk > BT_PAYLOAD_SIZE)
            chunk = BT_PAYLOAD_SIZE;
        s_tx_char->setValue((uint8_t *)(data + offset), chunk);
        s_tx_char->notify();
        offset += chunk;
    }
}

size_t bluetooth_recv(uint8_t *buf, size_t max_len)
{
    if (s_rx_head == s_rx_tail) return 0;
    size_t n = s_rx_slots[s_rx_tail].len;
    if (n > max_len) n = max_len;
    memcpy(buf, s_rx_slots[s_rx_tail].data, n);
    s_rx_tail = (s_rx_tail + 1) % BT_QUEUE_DEPTH;
    return n;
}
