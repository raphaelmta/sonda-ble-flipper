#include "scan.h"
#include "marauder_import.h"
#include <furi_hal_bt.h>
#include <furi_hal_serial.h>
#include <furi_ble/event_dispatcher.h>
#include <stdio.h>
#include <stdlib.h>

struct FuriMutex { int unused; };
static bool advertising;
static uint8_t scan_status;
static int adv_stops, adv_starts, scan_starts, scan_stops, handler_adds, handler_removes;
static bool last_scan_active;
static BleEventAckStatus (*registered_handler)(void*, void*);
static void* registered_context;
static uint32_t now_tick;
static struct FuriMutex mutex;
struct FuriStreamBuffer { uint8_t bytes[4096]; size_t len; };
struct FuriHalSerialHandle { int unused; };
static struct FuriHalSerialHandle serial;
bool sonda_marauder_import(BleScanCore* core, uint32_t tick, uint32_t* processed, uint32_t* malformed) { (void)core; (void)tick; *processed=*malformed=0; return false; }
FuriStreamBuffer* furi_stream_buffer_alloc(size_t size, size_t trigger) { (void)size; (void)trigger; return calloc(1,sizeof(FuriStreamBuffer)); }
void furi_stream_buffer_free(FuriStreamBuffer* b) { free(b); }
size_t furi_stream_buffer_send(FuriStreamBuffer* b, const void* data, size_t len, uint32_t wait) { (void)wait; if(b->len+len>sizeof(b->bytes)) return 0; memcpy(b->bytes+b->len,data,len); b->len+=len; return len; }
size_t furi_stream_buffer_receive(FuriStreamBuffer* b, void* data, size_t len, uint32_t wait) { (void)wait; if(len>b->len) len=b->len; memcpy(data,b->bytes,len); memmove(b->bytes,b->bytes+len,b->len-len); b->len-=len; return len; }
FuriHalSerialHandle* furi_hal_serial_control_acquire(int id) { (void)id; return &serial; }
void furi_hal_serial_control_release(FuriHalSerialHandle* h) { (void)h; }
void furi_hal_serial_init(FuriHalSerialHandle* h, uint32_t baud) { (void)h; (void)baud; }
void furi_hal_serial_deinit(FuriHalSerialHandle* h) { (void)h; }
void furi_hal_serial_async_rx_start(FuriHalSerialHandle* h, void (*cb)(FuriHalSerialHandle*, FuriHalSerialRxEvent, void*), void* context, bool dma) { (void)h; (void)cb; (void)context; (void)dma; }
void furi_hal_serial_async_rx_stop(FuriHalSerialHandle* h) { (void)h; }
uint8_t furi_hal_serial_async_rx(FuriHalSerialHandle* h) { (void)h; return 0; }
void furi_hal_serial_tx(FuriHalSerialHandle* h, const uint8_t* data, size_t len) { (void)h; (void)data; (void)len; }
void furi_hal_serial_tx_wait_complete(FuriHalSerialHandle* h) { (void)h; }

FuriMutex* furi_mutex_alloc(FuriMutexType type) { (void)type; return &mutex; }
void furi_mutex_free(FuriMutex* ptr) { (void)ptr; }
FuriStatus furi_mutex_acquire(FuriMutex* ptr, uint32_t timeout) {
    (void)ptr; (void)timeout; return FuriStatusOk;
}
void furi_mutex_release(FuriMutex* ptr) { (void)ptr; }
void furi_delay_ms(uint32_t milliseconds) { (void)milliseconds; }
uint32_t furi_get_tick(void) { return now_tick; }
uint32_t furi_ms_to_ticks(uint32_t milliseconds) { return milliseconds; }
bool furi_hal_bt_is_alive(void) { return true; }
FuriHalBtStack furi_hal_bt_get_radio_stack(void) { return FuriHalBtStackFull; }
bool furi_hal_bt_is_active(void) { return advertising; }
void furi_hal_bt_stop_advertising(void) { adv_stops++; advertising=false; }
void furi_hal_bt_start_advertising(void) { adv_starts++; advertising=true; }
uint8_t furi_hal_bt_start_scan(uint16_t interval, uint16_t window, bool active) {
    (void)interval; (void)window;
    last_scan_active=active;
    scan_starts++;
    return scan_status;
}
void furi_hal_bt_stop_scan(void) { scan_stops++; }
GapSvcEventHandler* ble_event_dispatcher_register_svc_handler(
    BleEventAckStatus (*handler)(void*, void*), void* context) {
    registered_handler=handler; registered_context=context; handler_adds++;
    return (GapSvcEventHandler*)&mutex;
}
void ble_event_dispatcher_unregister_svc_handler(GapSvcEventHandler* handler) {
    (void)handler; handler_removes++;
}

#define CHECK(condition) do { if(!(condition)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); return 1; \
} } while(0)

int main(void) {
    advertising=true;
    scan_status=0x82;
    BleScan* scan=ble_scan_alloc();
    CHECK(ble_scan_start(scan, BleScanPassive)==0x82);
    CHECK(!last_scan_active);
    CHECK(adv_stops==1 && adv_starts==1 && advertising);
    CHECK(scan_starts==1 && scan_stops==0);
    scan_status=0;
    CHECK(ble_scan_start(scan, BleScanActive)==0);
    CHECK(last_scan_active);
    uint8_t scan_response_event[]={0x04,0x3e,12,2,1,4,0,1,2,3,4,5,6,0,0xc0};
    CHECK(registered_handler(scan_response_event,registered_context)==BleEventAckFlowEnable);
    uint8_t weaker_response_event[]={0x04,0x3e,12,2,1,4,0,0,2,3,4,5,6,0,0xa6};
    CHECK(registered_handler(weaker_response_event,registered_context)==BleEventAckFlowEnable);
    BleDevice stable_order[2];
    CHECK(ble_scan_snapshot(scan,stable_order,2,15000)==2);
    CHECK(stable_order[0].addr[0]==0 && stable_order[1].addr[0]==1);
    BleScanMetrics metrics={0};
    ble_scan_get_metrics(scan,&metrics);
    CHECK(metrics.scan_responses==2);
    BleDevice visible[1];
    now_tick=16000;
    CHECK(ble_scan_snapshot(scan,visible,1,60000)==1);
    CHECK(ble_scan_snapshot(scan,visible,1,15000)==0);
    now_tick=60001;
    CHECK(ble_scan_snapshot(scan,visible,1,60000)==0);
    CHECK(adv_stops==2 && adv_starts==1 && !advertising);
    ble_scan_stop(scan);
    CHECK(scan_stops==1 && adv_starts==1); // keep radio for GATT
    scan_status=0x82;
    CHECK(ble_scan_start(scan, BleScanActive)==0x82);
    CHECK(adv_stops==2 && adv_starts==1 && !advertising); // GATT lease survives failure
    scan_status=0;
    CHECK(ble_scan_start(scan, BleScanActive)==0);
    CHECK(adv_stops==2 && adv_starts==1); // no second pause
    ble_scan_free(scan);
    CHECK(scan_stops==2 && adv_starts==2 && advertising);
    CHECK(handler_adds==1 && handler_removes==1);

    advertising=false;
    scan=ble_scan_alloc();
    CHECK(ble_scan_start(scan, BleScanPassive)==0);
    CHECK(!last_scan_active);
    ble_scan_free(scan);
    CHECK(adv_stops==2 && adv_starts==2 && !advertising);
    puts("scan_radio_test ok");
    return 0;
}
