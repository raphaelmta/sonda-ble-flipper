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
    size_t value_len;
    bool truncated;
    const char* status;
    const char* reason;
} SondaBleObservation;

typedef size_t (*SondaBleWrite)(void* context, const char* bytes, size_t len);
size_t sonda_ble_json_session(char* out,size_t cap,const SondaBleSession* session);
size_t sonda_ble_json_observation(char* out,size_t cap,const SondaBleObservation* observation);
bool sonda_ble_write_report(SondaBleWrite write,void* context,
                            const SondaBleSession* session,const SondaBleObservation* observation);
