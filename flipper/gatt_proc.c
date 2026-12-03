// gatt client procedures on the connected link, results arrive in gatt_event.c
#include "gatt_i.h"
#include <string.h>

#define OP_DISC_ALL_SERVICES 0xFD12
#define OP_DISC_ALL_CHARS    0xFD15
#define OP_DISC_ALL_DESCS    0xFD17
#define OP_READ_CHAR_VALUE   0xFD18
#define OP_READ_LONG_VALUE   0xFD1A
#define OP_READ_CHAR_DESC    0xFD22
#define OP_WRITE_CHAR_VALUE  0xFD1C
#define OP_WRITE_NO_RESP     0xFD23
#define OP_WRITE_CHAR_DESC   0xFD21

bool ble_gatt_discover_services(BleGatt* gatt) {
    uint8_t p[2];
    ble_gatt_lock(gatt);
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || gatt->info.state != BleGattStateReady) {
        ble_gatt_unlock(gatt);
        return false;
    }
    gatt->info.service_count = 0;
    gatt->info.services_done = true;
    ble_gatt_put16(p, gatt->conn_handle);
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_DISC_ALL_SERVICES, p, 2);
    if(!ok) {
        // refused, no procedure will run: let the next tick try again
        ble_gatt_lock(gatt);
        gatt->info.services_done = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

bool ble_gatt_discover_chars(BleGatt* gatt, uint8_t service_index) {
    uint8_t p[6];
    ble_gatt_lock(gatt);
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || gatt->info.state != BleGattStateReady ||
       service_index >= gatt->info.service_count) {
        ble_gatt_unlock(gatt);
        return false;
    }
    const BleGattService* s = &gatt->info.services[service_index];
    ble_gatt_put16(&p[0], gatt->conn_handle);
    ble_gatt_put16(&p[2], s->start);
    ble_gatt_put16(&p[4], s->end);
    gatt->chars_end = s->end;
    gatt->info.char_count = 0;
    return ble_gatt_command(gatt, BleGattStateBusy, OP_DISC_ALL_CHARS, p, 6);
}

void ble_gatt_select(BleGatt* gatt, uint8_t char_index) {
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(info->state != BleGattStateReady || char_index >= info->char_count) {
        ble_gatt_unlock(gatt);
        return;
    }
    uint16_t value_handle = info->chars[char_index].value_handle;
    gatt->value_char = char_index;
    // value, counter and cccd belong to one characteristic
    if(info->value_handle != value_handle) {
        info->value_handle = value_handle;
        info->value_len = 0;
        memset(info->value, 0, sizeof(info->value));
        info->value_updates = 0;
        info->read_attempted = false;
        info->read_ok = false;
        info->read_encrypted = false;
        info->cccd = 0;
        info->desc_count = 0;
        info->descs_truncated = false;
        info->descs_done = false;
        info->notifying = false;
        info->notify_mode = 0;
        info->notify_pending = false;
        info->stream_head = info->stream_count = 0;
        info->stream_dropped = 0;
        info->desc[0] = '\0';
        info->desc_done = false;
        info->truncated = false;
        info->value_overflow = false;
        info->long_done = false;
        info->write_done = false;
        info->write_confirmed = false;
        info->write_pending = false;
        info->write_len = 0;
        memset(info->write_value, 0, sizeof(info->write_value));
        gatt->desc_handle = 0;
        gatt->reading_desc = false;
        gatt->reading_long = false;
    }
    ble_gatt_unlock(gatt);
}

bool ble_gatt_write(BleGatt* gatt, const uint8_t* data, uint8_t len, bool without_response) {
    if(!gatt || (!data && len) || len > BLE_GATT_WRITE_MAX) return false;
    uint8_t p[5 + BLE_GATT_WRITE_MAX];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady ||
       gatt->value_char >= info->char_count ||
       info->chars[gatt->value_char].value_handle != info->value_handle ||
       !(info->chars[gatt->value_char].props &
         (without_response ? BLE_GATT_PROP_WRITE_NR : BLE_GATT_PROP_WRITE))) {
        ble_gatt_unlock(gatt);
        return false;
    }
    ble_gatt_put16(p, gatt->conn_handle);
    ble_gatt_put16(&p[2], info->value_handle);
    p[4] = len;
    if(len) memcpy(&p[5], data, len);
    info->write_len = len;
    info->write_handle = info->value_handle;
    info->write_without_response = without_response;
    info->write_encrypted = info->pair_encrypted;
    memset(info->write_value, 0, sizeof(info->write_value));
    if(len) memcpy(info->write_value, data, len);
    info->write_pending = !without_response;
    info->write_done = false;
    info->write_confirmed = false;
    bool ok = ble_gatt_command(gatt, without_response ? BleGattStateReady : BleGattStateBusy,
                               without_response ? OP_WRITE_NO_RESP : OP_WRITE_CHAR_VALUE, p, 5 + len);
    ble_gatt_lock(gatt);
    if(!ok) info->write_pending = false;
    else if(without_response) info->write_done = true; // HCI accepted; no ATT confirmation
    ble_gatt_unlock(gatt);
    return ok;
}

bool ble_gatt_write_descriptor(BleGatt* gatt, uint16_t handle, const uint8_t* data, uint8_t len) {
    if(!gatt || !handle || (!data && len) || len > BLE_GATT_WRITE_MAX) return false;
    uint8_t p[5 + BLE_GATT_WRITE_MAX];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    bool discovered = false;
    for(uint8_t i=0;i<info->desc_count;i++)
        if(info->descs[i].handle == handle) discovered = true;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady || !discovered) {
        ble_gatt_unlock(gatt);
        return false;
    }
    ble_gatt_put16(p, gatt->conn_handle);
    ble_gatt_put16(&p[2], handle);
    p[4] = len;
    if(len) memcpy(&p[5], data, len);
    info->write_len = len;
    info->write_handle = handle;
    info->write_without_response = false;
    info->write_encrypted = info->pair_encrypted;
    memset(info->write_value, 0, sizeof(info->write_value));
    if(len) memcpy(info->write_value, data, len);
    info->write_pending = true;
    info->write_done = false;
    info->write_confirmed = false;
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_WRITE_CHAR_DESC, p, 5 + len);
    if(!ok) {
        ble_gatt_lock(gatt);
        info->write_pending = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

bool ble_gatt_set_notify(BleGatt* gatt, uint8_t mode) {
    if(!gatt || mode > 2) return false;
    uint8_t p[7];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady ||
       gatt->value_char >= info->char_count || !info->descs_done || !info->cccd ||
       (mode == 1 && !(info->chars[gatt->value_char].props & BLE_GATT_PROP_NOTIFY)) ||
       (mode == 2 && !(info->chars[gatt->value_char].props & BLE_GATT_PROP_INDICATE))) {
        ble_gatt_unlock(gatt);
        return false;
    }
    ble_gatt_put16(p, gatt->conn_handle);
    ble_gatt_put16(&p[2], info->cccd);
    p[4] = 2;
    ble_gatt_put16(&p[5], mode);
    info->notify_pending = true;
    info->notify_requested = mode;
    info->write_pending = true;
    info->write_done = false;
    info->write_confirmed = false;
    info->write_handle = info->cccd;
    info->write_without_response = false;
    info->write_encrypted = info->pair_encrypted;
    info->write_len = 2;
    info->write_value[0] = mode;
    info->write_value[1] = 0;
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_WRITE_CHAR_DESC, p, sizeof(p));
    if(!ok) {
        ble_gatt_lock(gatt);
        info->notify_pending = false;
        info->write_pending = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

bool ble_gatt_read(BleGatt* gatt) {
    uint8_t p[4];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady ||
       !info->value_handle || gatt->value_char >= info->char_count ||
       !(info->chars[gatt->value_char].props & BLE_GATT_PROP_READ)) {
        ble_gatt_unlock(gatt);
        return false;
    }
    // a fresh read starts over: no leftover tail, no stale write result
    info->truncated = false;
    info->value_overflow = false;
    info->long_done = false;
    info->write_done = false;
    info->resume_read = false;
    info->read_attempted = true;
    info->read_ok = false;
    info->read_encrypted = info->pair_encrypted;
    info->value_len = 0;
    info->value_updates = 0;
    gatt->reading_long = false;
    ble_gatt_put16(&p[0], gatt->conn_handle);
    ble_gatt_put16(&p[2], info->value_handle);
    return ble_gatt_command(gatt, BleGattStateBusy, OP_READ_CHAR_VALUE, p, 4);
}

bool ble_gatt_read_long(BleGatt* gatt) {
    uint8_t p[6];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady ||
       !info->truncated || !info->value_handle) {
        ble_gatt_unlock(gatt);
        return false;
    }
    // one attempt per value: a short value would answer invalid offset
    info->truncated = false;
    info->long_done = false;
    gatt->reading_long = true;
    ble_gatt_put16(&p[0], gatt->conn_handle);
    ble_gatt_put16(&p[2], info->value_handle);
    ble_gatt_put16(&p[4], info->value_len); // read blob continues where the read stopped
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_READ_LONG_VALUE, p, 6);
    if(!ok) {
        ble_gatt_lock(gatt);
        gatt->reading_long = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

bool ble_gatt_discover_descs(BleGatt* gatt) {
    uint8_t p[6];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady ||
       !info->value_handle || gatt->value_char >= info->char_count) {
        ble_gatt_unlock(gatt);
        return false;
    }
    uint8_t next = gatt->value_char + 1;
    // the stack searches from Char_Handle + 1, an empty range is invalid params (0x92)
    int32_t start = info->value_handle;
    // descriptors sit between value and next declaration, which is next value handle - 1
    int32_t end = next < info->char_count ? info->chars[next].value_handle - 2 : gatt->chars_end;
    info->descs_done = true;
    info->desc_count = 0;
    info->descs_truncated = false;
    gatt->descs_end = end;
    if(end <= start) {
        ble_gatt_unlock(gatt);
        return false;
    }
    ble_gatt_put16(&p[0], gatt->conn_handle);
    ble_gatt_put16(&p[2], start);
    ble_gatt_put16(&p[4], end);
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_DISC_ALL_DESCS, p, 6);
    if(!ok) {
        // refused, no procedure will run: let the next tick try again
        ble_gatt_lock(gatt);
        info->descs_done = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

bool ble_gatt_read_desc(BleGatt* gatt) {
    uint8_t p[4];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    if(gatt->conn_handle == BLE_GATT_NO_HANDLE || info->state != BleGattStateReady) {
        ble_gatt_unlock(gatt);
        return false;
    }
    // one attempt per characteristic, a missing descriptor has no handle to read
    info->desc_done = true;
    info->desc[0] = '\0';
    if(!gatt->desc_handle) {
        ble_gatt_unlock(gatt);
        return false;
    }
    gatt->reading_desc = true;
    ble_gatt_put16(&p[0], gatt->conn_handle);
    ble_gatt_put16(&p[2], gatt->desc_handle);
    bool ok = ble_gatt_command(gatt, BleGattStateBusy, OP_READ_CHAR_DESC, p, 4);
    if(!ok) {
        // no response will come, don't let it eat the next one
        ble_gatt_lock(gatt);
        gatt->reading_desc = false;
        info->desc_done = false;
        ble_gatt_unlock(gatt);
    }
    return ok;
}

