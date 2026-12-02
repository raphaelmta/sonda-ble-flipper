// gatt client procedures on the connected link, results arrive in gatt_event.c
#include "gatt_i.h"
#include <string.h>

#define OP_DISC_ALL_SERVICES 0xFD12
#define OP_DISC_ALL_CHARS    0xFD15
#define OP_DISC_ALL_DESCS    0xFD17
#define OP_READ_CHAR_VALUE   0xFD18
#define OP_READ_LONG_VALUE   0xFD1A
#define OP_READ_CHAR_DESC    0xFD22

bool ble_gatt_discover_services(BleGatt* gatt) {
    uint8_t p[2];
    ble_gatt_lock(gatt);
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
        info->cccd = 0;
        info->descs_done = false;
        info->notifying = false;
        info->desc[0] = '\0';
        info->desc_done = false;
        info->truncated = false;
        info->value_overflow = false;
        info->long_done = false;
        info->write_done = false;
        gatt->desc_handle = 0;
        gatt->reading_desc = false;
        gatt->reading_long = false;
    }
    ble_gatt_unlock(gatt);
}

bool ble_gatt_read(BleGatt* gatt) {
    uint8_t p[4];
    ble_gatt_lock(gatt);
    BleGattInfo* info = &gatt->info;
    // a fresh read starts over: no leftover tail, no stale write result
    info->truncated = false;
    info->value_overflow = false;
    info->long_done = false;
    info->write_done = false;
    info->resume_read = false;
    info->read_attempted = true;
    info->read_ok = false;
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
    uint8_t next = gatt->value_char + 1;
    // the stack searches from Char_Handle + 1, an empty range is invalid params (0x92)
    int32_t start = info->value_handle;
    // descriptors sit between value and next declaration, which is next value handle - 1
    int32_t end = next < info->char_count ? info->chars[next].value_handle - 2 : gatt->chars_end;
    info->descs_done = true;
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

