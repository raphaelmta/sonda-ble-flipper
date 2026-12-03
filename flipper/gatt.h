#pragma once

#include "scan.h"

#define BLE_GATT_MAX_SERVICES 16
#define BLE_GATT_MAX_CHARS    24
#define BLE_GATT_MAX_DESCS    16
#define BLE_GATT_VALUE_LEN    512
#define BLE_GATT_NAME_LEN     20
// Default ATT MTU is 23; a write request/command can carry at most MTU - 3.
#define BLE_GATT_WRITE_MAX    20
#define BLE_GATT_STREAM_MAX   64
#define BLE_GATT_STREAM_VALUE 32

// characteristic properties (core spec vol 3 part g 3.3.1.1)
#define BLE_GATT_PROP_READ     0x02
#define BLE_GATT_PROP_WRITE_NR 0x04
#define BLE_GATT_PROP_WRITE    0x08
#define BLE_GATT_PROP_NOTIFY   0x10
#define BLE_GATT_PROP_INDICATE 0x20

// app side errors, distinct from hci/att codes
#define BLE_GATT_ERR_TIMEOUT 0xF0
#define BLE_GATT_ERR_CANCELLED 0xE1
// default att mtu 23, so a plain read stops at 20 bytes and needs a read blob for the rest
#define BLE_GATT_READ_CHUNK 20

typedef enum {
    BleGattStateIdle,
    BleGattStateConnecting,
    BleGattStateReady, // connected, no procedure running
    BleGattStateBusy, // discovery, read or write running
    BleGattStateFailed, // connect failed or link lost, see error
} BleGattState;

typedef enum {
    BleGattErrorNone,
    BleGattErrorAtt,
    BleGattErrorStack,
    BleGattErrorHci,
    BleGattErrorApp,
} BleGattErrorSource;

typedef enum {
    BlePairJustWorks,
    BlePairShowPasskey,
    BlePairEnterPasskey,
    BlePairCompareNumber,
} BlePairMode;

typedef struct {
    uint16_t start;
    uint16_t end;
    uint8_t uuid[16]; // little-endian as on air
    uint8_t uuid_len;
} BleGattService;

typedef struct {
    uint16_t value_handle;
    uint8_t props;
    uint8_t uuid[16];
    uint8_t uuid_len;
} BleGattChar;

typedef struct {
    uint16_t handle;
    uint8_t uuid[16];
    uint8_t uuid_len;
} BleGattDesc;

typedef struct {
    uint32_t tick;
    uint16_t handle;
    uint8_t len;
    uint8_t original_len;
    bool indication;
    bool encrypted;
    uint8_t value[BLE_GATT_STREAM_VALUE];
} BleGattStreamEvent;

typedef struct {
    BleGattState state;
    uint8_t error; // last error code, 0 = none
    BleGattErrorSource error_source;
    BleGattService services[BLE_GATT_MAX_SERVICES];
    uint8_t service_count;
    bool services_done;
    BleGattChar chars[BLE_GATT_MAX_CHARS];
    uint8_t char_count;
    uint16_t value_handle; // characteristic whose value is held below
    uint8_t value[BLE_GATT_VALUE_LEN];
    uint16_t value_len;
    uint32_t value_updates;
    bool read_attempted;
    bool read_ok;
    bool read_encrypted; // security state when the value arrived, not when report is saved
    uint16_t cccd; // its client config descriptor, 0 = none found
    BleGattDesc descs[BLE_GATT_MAX_DESCS];
    uint8_t desc_count;
    bool descs_truncated;
    bool descs_done;
    bool notifying; // notifications or indications enabled
    bool notify_pending;
    uint8_t notify_mode; // 0 off, 1 notify, 2 indicate
    uint8_t notify_requested;
    uint32_t notify_started;
    bool notify_timed_out;
    BleGattStreamEvent stream[BLE_GATT_STREAM_MAX];
    uint8_t stream_head;
    uint8_t stream_count;
    uint32_t stream_dropped;
    // 0x2A00 value, the only real name apple devices ever hand out
    char peer_name[BLE_SCAN_NAME_LEN];
    bool peer_name_set;
    char desc[BLE_GATT_NAME_LEN]; // 0x2901 user description of the selected char
    bool desc_done; // search and read attempted, don't ask again
    // read long: the plain read came back full, the rest is appended from read blobs
    bool truncated;
    bool value_overflow;
    bool long_done; // fetched the rest already, don't ask again
    // write char value: pending until the procedure complete arrives
    bool write_pending;
    bool write_done;
    bool write_confirmed;
    uint8_t write_len;
    uint8_t write_value[BLE_GATT_WRITE_MAX];
    uint16_t write_handle;
    bool write_without_response;
    bool write_encrypted;
    // pairing, 0 none, 1 running, 2 paired, 3 failed (see pair_reason)
    uint8_t pair_state;
    uint8_t pair_reason;
    bool pair_confirm; // numeric comparison prompt waits for OK / Back
    bool pair_enter; // passkey request waits for six digits
    bool pair_show; // generated passkey is visible until completion
    bool pair_encrypted;
    bool pair_bond_requested;
    BlePairMode pair_mode;
    bool resume_read; // continue a long read when the operator asks
    uint32_t pair_numeric;
    // connect target, survives the per-attempt info reset
    uint8_t peer_addr[6];
    bool peer_set;
} BleGattInfo;

typedef struct BleGatt BleGatt;

BleGatt* ble_gatt_alloc(void);
void ble_gatt_free(BleGatt* gatt);

/** scan must be stopped first, only one gap procedure runs at a time */
bool ble_gatt_connect(BleGatt* gatt, const BleDevice* dev);
bool ble_gatt_pair_begin(BleGatt* gatt, BlePairMode mode, bool bonding);
bool ble_gatt_pair_passkey(BleGatt* gatt, uint32_t passkey);
bool ble_gatt_pair_confirm(BleGatt* gatt, bool accept);
void ble_gatt_pair_cancel(BleGatt* gatt);
/** Run on the app thread; responds to display prompts and restores profile security. */
void ble_gatt_pair_maintain(BleGatt* gatt);
/** returns at once, link down arrives as event */
void ble_gatt_disconnect(BleGatt* gatt);
/** call periodically: cancels connection attempts that hang, hangs up abandoned links */
void ble_gatt_tick(BleGatt* gatt);

bool ble_gatt_discover_services(BleGatt* gatt);
bool ble_gatt_discover_chars(BleGatt* gatt, uint8_t service_index);
/** picks the characteristic the calls below work on */
void ble_gatt_select(BleGatt* gatt, uint8_t char_index);
bool ble_gatt_read(BleGatt* gatt);
/** fetches the bytes past the first read chunk, appended to the value */
bool ble_gatt_read_long(BleGatt* gatt);
/** Writes only when the selected characteristic has the requested property. */
bool ble_gatt_write(BleGatt* gatt, const uint8_t* data, uint8_t len, bool without_response);
/** Writes a descriptor previously discovered for the selected characteristic. */
bool ble_gatt_write_descriptor(BleGatt* gatt, uint16_t handle, const uint8_t* data, uint8_t len);
/** Configure the selected characteristic's CCCD: 0 off, 1 notify, 2 indicate. */
bool ble_gatt_set_notify(BleGatt* gatt, uint8_t mode);
/** looks for its cccd, sets descs_done */
bool ble_gatt_discover_descs(BleGatt* gatt);
/** reads the char's 0x2901 name, sets desc_done */
bool ble_gatt_read_desc(BleGatt* gatt);
void ble_gatt_snapshot(BleGatt* gatt, BleGattInfo* out);
