#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#define BLE_LEGACY_DATA_MAX 31
#define BLE_SCAN_QUEUE_CAPACITY 32

typedef struct {
    uint8_t event_type;
    uint8_t addr_type;
    uint8_t addr[6];
    uint8_t data_len;
    uint8_t data[BLE_LEGACY_DATA_MAX];
    int8_t rssi;
    uint32_t tick;
} BleLegacyReport;

typedef struct {
    _Atomic uint32_t head;
    _Atomic uint32_t tail;
    BleLegacyReport slots[BLE_SCAN_QUEUE_CAPACITY];
} BleScanQueue;

bool ble_scan_queue_push(BleScanQueue* q, const BleLegacyReport* report);
bool ble_scan_queue_pop(BleScanQueue* q, BleLegacyReport* out);
/** Decode one legacy HCI report; false for a truncated or oversized report. */
bool ble_scan_decode_legacy(const uint8_t* raw, size_t available, BleLegacyReport* out, size_t* consumed);
