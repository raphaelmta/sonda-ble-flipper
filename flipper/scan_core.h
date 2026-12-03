#pragma once
#include "scan.h"
#include "scan_queue.h"

typedef struct {
    BleDevice devices[BLE_SCAN_MAX_DEVICES];
    size_t count;
    uint32_t evicted;
} BleScanCore;

bool ble_scan_core_accept(BleScanCore* core, const BleLegacyReport* report);
bool ble_scan_core_accept_external(BleScanCore* core, const SondaWireReport* report, uint32_t tick);
