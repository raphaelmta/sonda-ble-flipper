#include "gatt_i.h"
#include <furi_hal_bt.h>
#include <furi_hal_random.h>

#define OP_SEND_PAIRING_REQ 0xFC9F
#define OP_PASS_KEY_RESP    0xFC88
#define OP_NUMERIC_CONFIRM  0xFCA5

static uint8_t io_for_mode(BlePairMode mode) {
    switch(mode) {
    case BlePairJustWorks: return 3; // no input, no output
    case BlePairShowPasskey: return 0; // display only
    case BlePairEnterPasskey: return 2; // keyboard only
    case BlePairCompareNumber: return 1; // display yes/no
    default: return 0xff;
    }
}

bool ble_gatt_pair_begin(BleGatt* gatt, BlePairMode mode, bool bonding) {
    uint8_t io = io_for_mode(mode);
    if(!gatt || io == 0xff) return false;
    ble_gatt_lock(gatt);
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE ||
       gatt->info.state != BleGattStateReady || gatt->info.pair_state == 1 ||
       gatt->info.notifying || gatt->info.notify_pending) {
        ble_gatt_unlock(gatt);
        return false;
    }
    uint16_t handle = gatt->conn_handle;
    gatt->info.pair_state = 1;
    gatt->info.pair_reason = 0;
    gatt->info.pair_mode = mode;
    gatt->info.pair_bond_requested = bonding;
    gatt->info.pair_confirm = false;
    gatt->info.pair_enter = false;
    gatt->pair_started = furi_get_tick();
    ble_gatt_unlock(gatt);

    uint8_t status = furi_hal_bt_pairing_configure(io, mode != BlePairJustWorks, bonding);
    if(!status) {
        ble_gatt_lock(gatt);
        gatt->pair_configured = true;
        ble_gatt_unlock(gatt);
        // This is an explicit operator request; an old controller bond must not suppress it.
        uint8_t p[] = {handle & 0xff, handle >> 8, 1};
        status = furi_hal_bt_hci_command(OP_SEND_PAIRING_REQ, p, sizeof(p), NULL, 0);
    }
    if(status) {
        ble_gatt_lock(gatt);
        if(gatt->info.pair_state == 1) {
            gatt->info.pair_state = 3;
            gatt->info.pair_reason = status;
        }
        bool restore = gatt->pair_configured;
        gatt->pair_configured = false;
        ble_gatt_unlock(gatt);
        if(restore) furi_hal_bt_pairing_restore();
    }
    return status == 0;
}

bool ble_gatt_pair_passkey(BleGatt* gatt, uint32_t passkey) {
    if(!gatt || passkey > 999999) return false;
    ble_gatt_lock(gatt);
    if(gatt->info.pair_state != 1 || !gatt->passkey_pending ||
       gatt->conn_handle == BLE_GATT_NO_HANDLE) {
        ble_gatt_unlock(gatt);
        return false;
    }
    uint16_t handle = gatt->conn_handle;
    gatt->passkey_pending = false;
    gatt->info.pair_enter = false;
    ble_gatt_unlock(gatt);
    uint8_t p[] = {handle & 0xff, handle >> 8, passkey & 0xff, (passkey >> 8) & 0xff,
                   (passkey >> 16) & 0xff, (passkey >> 24) & 0xff};
    return furi_hal_bt_hci_command(OP_PASS_KEY_RESP, p, sizeof(p), NULL, 0) == 0;
}

bool ble_gatt_pair_confirm(BleGatt* gatt, bool accept) {
    if(!gatt) return false;
    ble_gatt_lock(gatt);
    if(gatt->info.pair_state != 1 || !gatt->info.pair_confirm ||
       gatt->conn_handle == BLE_GATT_NO_HANDLE) {
        ble_gatt_unlock(gatt);
        return false;
    }
    uint16_t handle = gatt->conn_handle;
    gatt->info.pair_confirm = false;
    ble_gatt_unlock(gatt);
    uint8_t p[] = {handle & 0xff, handle >> 8, accept ? 1 : 0};
    return furi_hal_bt_hci_command(OP_NUMERIC_CONFIRM, p, sizeof(p), NULL, 0) == 0;
}

void ble_gatt_pair_cancel(BleGatt* gatt) {
    if(!gatt) return;
    ble_gatt_lock(gatt);
    bool pending = gatt->info.pair_state == 1;
    bool confirm = gatt->info.pair_confirm;
    ble_gatt_unlock(gatt);
    if(!pending) return;
    if(confirm) ble_gatt_pair_confirm(gatt, false);
    ble_gatt_lock(gatt);
    gatt->info.pair_state = 3;
    gatt->info.pair_reason = BLE_GATT_ERR_CANCELLED;
    gatt->info.pair_enter = false;
    gatt->info.pair_show = false;
    gatt->passkey_pending = false;
    ble_gatt_unlock(gatt);
    ble_gatt_disconnect(gatt);
}

void ble_gatt_pair_maintain(BleGatt* gatt) {
    if(!gatt) return;
    ble_gatt_lock(gatt);
    bool timeout = gatt->info.pair_state == 1 &&
                   furi_get_tick() - gatt->pair_started >= furi_ms_to_ticks(30000);
    bool show = gatt->info.pair_state == 1 && gatt->passkey_pending &&
                gatt->info.pair_mode == BlePairShowPasskey;
    bool unsupported_passkey = gatt->info.pair_state == 1 && gatt->passkey_pending &&
                               gatt->info.pair_mode != BlePairShowPasskey &&
                               gatt->info.pair_mode != BlePairEnterPasskey;
    ble_gatt_unlock(gatt);
    if(timeout) {
        ble_gatt_pair_cancel(gatt);
        ble_gatt_lock(gatt);
        gatt->info.pair_reason = BLE_GATT_ERR_TIMEOUT;
        ble_gatt_unlock(gatt);
    }
    else if(unsupported_passkey) ble_gatt_pair_cancel(gatt);
    else if(show) {
        uint32_t code = furi_hal_random_get() % 1000000;
        ble_gatt_lock(gatt);
        gatt->info.pair_numeric = code;
        gatt->info.pair_show = true;
        ble_gatt_unlock(gatt);
        if(!ble_gatt_pair_passkey(gatt, code)) ble_gatt_pair_cancel(gatt);
    }
    ble_gatt_lock(gatt);
    bool restore = gatt->pair_configured && gatt->info.pair_state != 1;
    if(restore) gatt->pair_configured = false;
    ble_gatt_unlock(gatt);
    if(restore) furi_hal_bt_pairing_restore();
}
