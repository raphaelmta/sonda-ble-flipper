#include "scan_queue.h"
#include <string.h>

bool ble_scan_decode_legacy(const uint8_t* raw, size_t available, BleLegacyReport* out, size_t* consumed) {
    if(!raw || !out || !consumed || available < 10) return false;
    uint8_t data_len = raw[8];
    if(data_len > BLE_LEGACY_DATA_MAX || available < (size_t)10 + data_len) return false;
    memset(out, 0, sizeof(*out));
    out->event_type = raw[0];
    out->addr_type = raw[1];
    memcpy(out->addr, &raw[2], 6);
    out->data_len = data_len;
    memcpy(out->data, &raw[9], data_len);
    out->rssi = (int8_t)raw[9 + data_len];
    *consumed = (size_t)10 + data_len;
    return true;
}

bool ble_scan_queue_push(BleScanQueue* q, const BleLegacyReport* report) {
    if(!q || !report || report->data_len > BLE_LEGACY_DATA_MAX) return false;
    uint32_t head = atomic_load_explicit(&q->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&q->tail, memory_order_acquire);
    if(head - tail >= BLE_SCAN_QUEUE_CAPACITY) return false;
    q->slots[head % BLE_SCAN_QUEUE_CAPACITY] = *report;
    atomic_store_explicit(&q->head, head + 1, memory_order_release);
    return true;
}

bool ble_scan_queue_pop(BleScanQueue* q, BleLegacyReport* out) {
    if(!q || !out) return false;
    uint32_t tail = atomic_load_explicit(&q->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&q->head, memory_order_acquire);
    if(tail == head) return false;
    *out = q->slots[tail % BLE_SCAN_QUEUE_CAPACITY];
    atomic_store_explicit(&q->tail, tail + 1, memory_order_release);
    return true;
}
