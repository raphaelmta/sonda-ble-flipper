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
uint32_t furi_get_tick(void) { return 1234; }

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
    CHECK(!gatt.info.read_encrypted);
    reset(); gatt.info.pair_encrypted=true;
    vendor(0x0C07, (const uint8_t[]){1, 'z'}, 2);
    CHECK(gatt.info.read_encrypted);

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

    // A failed ST procedure is a controller/stack status, not an ATT response.
    reset();
    gatt.info.state = BleGattStateBusy;
    vendor(0x0C10, (const uint8_t[]){0x91}, 1);
    CHECK(gatt.info.error == 0x91 && gatt.info.error_source == BleGattErrorStack);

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
    CHECK(gatt.info.error_source == BleGattErrorAtt);

    // A confirmed write completes only after the matching procedure result.
    reset(); gatt.info.write_pending=true; gatt.info.state=BleGattStateBusy;
    vendor(0x0C10, (const uint8_t[]){0}, 1);
    CHECK(gatt.info.write_done && gatt.info.write_confirmed && !gatt.info.write_pending);
    reset(); gatt.info.write_pending=true; gatt.info.state=BleGattStateBusy;
    vendor(0x0C11, (const uint8_t[]){0x1C,0x25,0,0x05}, 4);
    CHECK(gatt.info.write_done && !gatt.info.write_confirmed);

    // Discovered descriptors are available for explicit writes.
    reset(); gatt.descs_end=0x0030;
    vendor(0x0C04, (const uint8_t[]){1,8,0x26,0,0x02,0x29,0x27,0,0x01,0x29}, 10);
    CHECK(gatt.info.desc_count==2 && gatt.info.cccd==0x26);
    CHECK(gatt.info.descs[1].handle==0x27 && gatt.info.descs[1].uuid_len==2);

    // Notification is captured only for the subscribed handle; indication still gets ACK.
    reset(); gatt.info.notifying=true; gatt.info.notify_mode=1; gatt.info.pair_encrypted=true;
    vendor(0x0C0F, (const uint8_t[]){0x16,0,2,0xAA,0xBB}, 5);
    CHECK(gatt.info.stream_count==1 && gatt.info.stream[0].value[0]==0xAA);
    CHECK(gatt.info.stream[0].encrypted);
    vendor(0x0C0F, (const uint8_t[]){0x17,0,1,0xEE}, 4);
    CHECK(gatt.info.stream_count==1);
    vendor(0x0C0E, (const uint8_t[]){0x16,0,1,0xCC}, 4);
    CHECK(gatt.confirm_pending && gatt.info.stream_count==1);
    gatt.info.notify_mode=2;
    vendor(0x0C0E, (const uint8_t[]){0x16,0,1,0xDD}, 4);
    CHECK(gatt.info.stream_count==2 && gatt.info.stream[1].indication);
    for(unsigned i=0;i<BLE_GATT_STREAM_MAX;i++)
        vendor(0x0C0E, (const uint8_t[]){0x16,0,1,0xDD}, 4);
    CHECK(gatt.info.stream_count==BLE_GATT_STREAM_MAX && gatt.info.stream_dropped==2);

    reset(); gatt.info.notify_pending=true; gatt.info.notify_requested=1;
    gatt.info.write_pending=true; gatt.info.state=BleGattStateBusy;
    vendor(0x0C10, (const uint8_t[]){0}, 1);
    CHECK(gatt.info.notifying && gatt.info.notify_mode==1);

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

    // Pairing events are claimed only for the central link selected by the operator.
    reset(); gatt.info.pair_state=1; gatt.info.pair_mode=BlePairEnterPasskey;
    CHECK(vendor_on(0x0099, 0x0402, NULL, 0) == BleEventNotAck);
    CHECK(!gatt.passkey_pending);
    CHECK(vendor(0x0402, NULL, 0) == BleEventAckFlowEnable);
    CHECK(gatt.passkey_pending && gatt.info.pair_enter && gatt.info.pair_state==1);
    reset(); gatt.info.pair_state=1;
    CHECK(vendor(0x0409, (const uint8_t[]){0x4E,0x5E,0x01,0x00}, 4) == BleEventAckFlowEnable);
    CHECK(gatt.info.pair_confirm && gatt.info.pair_numeric==89678);
    CHECK(vendor(0x0401, (const uint8_t[]){0,0}, 2) == BleEventAckFlowEnable);
    CHECK(gatt.info.pair_state==2 && !gatt.info.pair_confirm);
    reset(); gatt.info.pair_state=1;
    vendor(0x0401, (const uint8_t[]){2,1}, 2);
    CHECK(gatt.info.pair_state==3 && gatt.info.pair_reason==1);
    reset();
    uint8_t encrypted[] = {0x04,0x08,4,0,0x40,0,1};
    CHECK(ble_gatt_event_handler(encrypted,&gatt)==BleEventAckFlowEnable);
    CHECK(gatt.info.pair_encrypted);
    encrypted[4]=0x99;
    CHECK(ble_gatt_event_handler(encrypted,&gatt)==BleEventNotAck);

    // disconnect ends the link and keeps the reason
    reset();
    {
        uint8_t pckt[] = {0x04, 0x05, 4, 0x00, 0x40, 0x00, 0x13};
        CHECK(ble_gatt_event_handler(pckt, &gatt) == BleEventAckFlowEnable);
    }
    CHECK(gatt.conn_handle == BLE_GATT_NO_HANDLE);
    CHECK(gatt.info.state == BleGattStateFailed);
    CHECK(gatt.info.error == 0x13);
    reset(); gatt.info.pair_state=1; gatt.info.pair_enter=true;
    {
        uint8_t pckt[] = {0x04, 0x05, 4, 0x00, 0x40, 0x00, 0x13};
        ble_gatt_event_handler(pckt, &gatt);
    }
    CHECK(gatt.info.pair_state==3 && !gatt.info.pair_enter);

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
