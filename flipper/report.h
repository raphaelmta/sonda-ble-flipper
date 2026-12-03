#pragma once
#include "scan.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t session_id;
    uint32_t duration_ms;
    uint8_t scan_status;
    BleScanMode scan_mode;
    BleScanMetrics metrics;
} SondaBleSession;

typedef struct {
    uint32_t session_id;
    const char* device_id;
    const char* collector;
    const char* source;
    const char* uuid;
    int8_t rssi;
    bool connectable;
    bool scan_response;
    bool random_address;
    bool read_attempted;
    bool read_ok;
    bool unpaired;
    uint8_t att_error;
    uint8_t error_code;
    const char* error_source;
    size_t value_len;
    bool truncated;
    const char* status;
    const char* reason;
    uint8_t address[6]; // controller byte order
    uint8_t address_type;
    const char* name;
    const char* name_source;
    bool manufacturer_present;
    uint16_t manufacturer_id;
    const uint8_t* manufacturer_data;
    size_t manufacturer_len;
    bool manufacturer_truncated;
    const uint8_t* adv_data;
    size_t adv_len;
    const uint8_t* scan_rsp_data;
    size_t scan_rsp_len;
    const uint8_t* value;
    size_t value_bytes_len;
    uint16_t value_handle;
    const char* security;
    bool bond_requested;
    bool write_attempted;
    bool write_done;
    bool write_confirmed;
    bool write_without_response;
    uint32_t event_tick;
    uint32_t stream_dropped;
    bool indication;
    bool legacy_advertising;
    uint8_t sid;
    uint8_t primary_phy;
    uint8_t secondary_phy;
    int8_t tx_power;
    uint8_t data_status;
    uint16_t original_adv_len;
} SondaBleObservation;

typedef size_t (*SondaBleWrite)(void* context, const char* bytes, size_t len);
size_t sonda_ble_json_session(char* out,size_t cap,const SondaBleSession* session);
size_t sonda_ble_json_observation(char* out,size_t cap,const SondaBleObservation* observation);
bool sonda_ble_write_report(SondaBleWrite write,void* context,
                            const SondaBleSession* session,const SondaBleObservation* observation);
