// host test for the event side: read blob, write completion, pairing.
// compiles the real gatt_event.c against stub locks, no radio involved.
#include "gatt_i.h"

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
    do {                                                         \
        checks++;                                                \
        if(!(cond)) {                                            \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            fails++;                                             \
        }                                                        \
    } while(0)

static int locks, unlocks;

FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout) {
    UNUSED(mutex);
    UNUSED(timeout);
    locks++;
    return FuriStatusOk;
}
void furi_mutex_release(FuriMutex* mutex) {
    UNUSED(mutex);
    unlocks++;
}

static BleGatt gatt;

static void reset(void) {
    memset(&gatt, 0, sizeof(gatt));
    gatt.conn_handle = 0x0040;
    gatt.info.state = BleGattStateReady;
    gatt.info.value_handle = 0x0016;
    locks = unlocks = 0;
}

// vendor event: hci packet type, event code, param len, then ecode, conn handle, payload
static BleEventAckStatus vendor_on(
    uint16_t conn,
    uint16_t ecode,
    const uint8_t* payload,
    uint8_t payload_len) {
    uint8_t pckt[64] = {0x04, 0xFF, 0, 0, 0, conn & 0xFF, conn >> 8};
    pckt[2] = (uint8_t)(4 + payload_len);
    pckt[3] = ecode & 0xFF;
    pckt[4] = ecode >> 8;
    if(payload_len) memcpy(&pckt[7], payload, payload_len);
    return ble_gatt_event_handler(pckt, &gatt);
}

static BleEventAckStatus vendor(uint16_t ecode, const uint8_t* payload, uint8_t payload_len) {
    return vendor_on(0x0040, ecode, payload, payload_len);
}

int main(void) {
    int checks = 0, fails = 0;
    uint8_t v[32];

    // a read that fills the mtu marks the value as truncated
    reset();
    memset(v, 'A', sizeof(v));
    vendor(0x0C07, (const uint8_t[]){20, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
                                     'N', 'O', 'P', 'Q', 'R', 'S', 'T'},
           21);
    CHECK(gatt.info.value_len == 20);
    CHECK(gatt.info.truncated);
    CHECK(!gatt.info.long_done);
    vendor(0x0C10, (const uint8_t[]){0x00}, 1);
    CHECK(gatt.info.truncated && !gatt.info.long_done);
    CHECK(locks == 2 && unlocks == 2); // one balanced lock per event

    // a short read is a complete value
    reset();
    vendor(0x0C07, (const uint8_t[]){3, 'x', 'y', 'z'}, 4);
    CHECK(gatt.info.value_len == 3 && !gatt.info.truncated);

    // read blob appends where the plain read stopped
    reset();
    gatt.reading_long = true;
    gatt.info.value_len = 20;
    memset(gatt.info.value, 'a', 20);
    vendor(0x0C08, (const uint8_t[]){4, 'b', 'b', 'b', 'b'}, 5);
    CHECK(gatt.info.value_len == 24);
    CHECK(gatt.info.value[19] == 'a' && gatt.info.value[20] == 'b');

    // ...and stops at the value buffer instead of overrunning it
    reset();
    gatt.reading_long = true;
    gatt.info.value_len = BLE_GATT_VALUE_LEN - 2;
    vendor(0x0C08, (const uint8_t[]){8, 1, 2, 3, 4, 5, 6, 7, 8}, 9);
    CHECK(gatt.info.value_len == BLE_GATT_VALUE_LEN);

    // procedure complete ends the read long
    reset();
    gatt.reading_long = true;
    gatt.info.truncated = true;
    gatt.info.state = BleGattStateBusy;
    vendor(0x0C10, (const uint8_t[]){0x00}, 1);
    CHECK(!gatt.reading_long);
    CHECK(!gatt.info.long_done && gatt.info.truncated);
    CHECK(gatt.info.state == BleGattStateReady);

    // invalid offset while reading long is the end of the value, not an error
    reset();
    gatt.reading_long = true;
    gatt.info.state = BleGattStateBusy;
    vendor(0x0C11, (const uint8_t[]){0x1A, 0x18, 0x00, 0x07}, 4);
    CHECK(!gatt.reading_long && gatt.info.long_done);
    CHECK(gatt.info.error == 0);

    // a real error during read long still shows
    reset();
    gatt.reading_long = true;
    vendor(0x0C11, (const uint8_t[]){0x1A, 0x18, 0x00, 0x05}, 4);
    CHECK(gatt.info.error == 0x05 && gatt.info.long_done);

    // Central link completion must match the selected address and type.
    reset();
    gatt.conn_handle = BLE_GATT_NO_HANDLE;
    gatt.info.state = BleGattStateConnecting;
    gatt.peer_set = true;
    gatt.peer_addr[0] = 0xAA;
    gatt.peer_addr_type = 1;
    {
        uint8_t wrong[] = {0x04,0x3E,12,0x01,0,0x40,0,0,1,0xBB,0,0,0,0,0};
        CHECK(ble_gatt_event_handler(wrong,&gatt) == BleEventNotAck);
        CHECK(gatt.conn_handle == BLE_GATT_NO_HANDLE);
        wrong[9] = 0xAA;
        CHECK(ble_gatt_event_handler(wrong,&gatt) == BleEventAckFlowEnable);
        CHECK(gatt.conn_handle == 0x40 && gatt.info.state == BleGattStateReady);
    }

    // Protection errors remain evidence; no automatic pairing is requested.
    reset();
    vendor(0x0C11, (const uint8_t[]){0x18, 0x18, 0x00, 0x05}, 4);
    CHECK(gatt.info.error == 0x05);
    CHECK(!gatt.passkey_pending && !gatt.authorize_pending && !gatt.rebond_pending);
    reset();
    vendor_on(0x0099, 0x0C07, (const uint8_t[]){1, 'x'}, 2);
    CHECK(gatt.info.value_len == 0);

    // disconnect ends the link and keeps the reason
    reset();
    {
        uint8_t pckt[] = {0x04, 0x05, 4, 0x00, 0x40, 0x00, 0x13};
        CHECK(ble_gatt_event_handler(pckt, &gatt) == BleEventAckFlowEnable);
    }
    CHECK(gatt.conn_handle == BLE_GATT_NO_HANDLE);
    CHECK(gatt.info.state == BleGattStateFailed);
    CHECK(gatt.info.error == 0x13);

    // our own hang-up is not an error
    reset();
    gatt.info.state = BleGattStateIdle;
    {
        uint8_t pckt[] = {0x04, 0x05, 4, 0x00, 0x40, 0x00, 0x16};
        ble_gatt_event_handler(pckt, &gatt);
    }
    CHECK(gatt.info.state == BleGattStateIdle && gatt.info.error == 0);

    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
