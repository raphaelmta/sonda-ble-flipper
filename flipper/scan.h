#pragma once

#include <furi.h>
#include "marauder_wire.h"

#define BLE_SCAN_MAX_DEVICES 32
#define BLE_SCAN_NAME_LEN    32
#define BLE_SCAN_NO_COMPANY  0xFFFF
// One legacy AD structure can hold at most 27 manufacturer bytes after company id.
#define BLE_SCAN_MF_LEN   27
#define BLE_SCAN_SD_LEN   4 // service data after its 16-bit uuid
#define BLE_SCAN_UUID_MAX 3 // advertised 16-bit service uuids

typedef struct {
    uint8_t addr[6]; // little-endian, as sent by controller
    uint8_t addr_type;
    int8_t rssi;
    float rssi_avg;
    uint32_t last_seen;
    uint32_t seen_count;
    uint16_t company;
    uint8_t apple_type; // continuity message type, 0 = none
    uint16_t apple_model; // proximity pairing model id (airpods/beats)
    uint8_t mf_len;
    uint8_t mf[BLE_SCAN_MF_LEN]; // manufacturer data, company id in dev->company
    bool mf_truncated;
    uint16_t adv_data_len;
    uint8_t adv_data[SONDA_EXT_DATA_MAX];
    uint8_t scan_rsp_data_len;
    uint8_t scan_rsp_data[31];
    uint8_t sd_len;
    uint16_t sd_uuid;
    uint8_t sd[BLE_SCAN_SD_LEN];
    uint8_t uuid_count;
    uint16_t uuids[BLE_SCAN_UUID_MAX];
    uint8_t uuid32_count;
    uint32_t uuids32[2];
    uint8_t uuid128_count;
    uint8_t uuids128[1][16];
    bool name_truncated;
    bool uuid_truncated;
    bool connectable;
    bool scan_rsp; // answered an active scan request
    bool external;
    bool legacy;
    uint8_t sid;
    uint8_t primary_phy;
    uint8_t secondary_phy;
    int8_t tx_power;
    uint8_t data_status;
    uint16_t original_adv_len;
    char name[BLE_SCAN_NAME_LEN];
    // 0x2A00 read over gatt, wins over the advertised name: apple never sends one
    char gatt_name[BLE_SCAN_NAME_LEN];
} BleDevice;

typedef struct BleScan BleScan;
typedef enum { BleScanPassive = 0, BleScanActive = 1, BleScanMarauder = 2, BleScanMarauderUsb = 3 } BleScanMode;

BleScan* ble_scan_alloc(void);
void ble_scan_free(BleScan* scan);

#define BLE_SCAN_UNSUPPORTED 0xFF

/** 0 on success, BLE status code on failure, BLE_SCAN_UNSUPPORTED on light stack */
uint8_t ble_scan_start(BleScan* scan, BleScanMode mode);
void ble_scan_stop(BleScan* scan);
bool ble_scan_is_supported(void);

/** copy devices seen within max_age_ms, strongest first, returns count */
size_t ble_scan_snapshot(BleScan* scan, BleDevice* out, size_t max, uint32_t max_age_ms);
typedef struct {
    uint32_t received, processed, scan_responses, malformed, dropped, ignored, evicted;
} BleScanMetrics;
void ble_scan_poll(BleScan* scan);
void ble_scan_get_metrics(BleScan* scan, BleScanMetrics* out);
uint32_t ble_scan_report_count(BleScan* scan);
bool ble_scan_running(BleScan* scan);
