#include "scan_queue.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    BleScanQueue q = {0};
    BleLegacyReport r = {0}, out = {0};
    r.data_len = 31; r.addr[0] = 0xAB; r.data[0] = 0x42;
    for(int i=0;i<BLE_SCAN_QUEUE_CAPACITY;i++) assert(ble_scan_queue_push(&q,&r));
    assert(!ble_scan_queue_push(&q,&r));
    for(int i=0;i<BLE_SCAN_QUEUE_CAPACITY;i++) {
        assert(ble_scan_queue_pop(&q,&out));
        assert(out.addr[0]==0xAB && out.data[0]==0x42 && out.data_len==31);
    }
    assert(!ble_scan_queue_pop(&q,&out));
    assert(ble_scan_queue_push(&q,&r));
    assert(ble_scan_queue_pop(&q,&out));
    const uint8_t raw[] = {0, 1, 1,2,3,4,5,6, 2, 2,1, -42};
    size_t consumed = 0;
    assert(!ble_scan_decode_legacy(raw, sizeof(raw)-1, &out, &consumed));
    assert(ble_scan_decode_legacy(raw, sizeof(raw), &out, &consumed));
    assert(consumed == sizeof(raw) && out.data_len == 2 && out.rssi == -42);
    puts("scan_queue_test ok");
}
