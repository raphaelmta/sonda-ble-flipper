#include "scan.h"
#include "scan_core.h"
#include "scan_queue.h"
#include <furi_hal_bt.h>
#include <furi_ble/event_dispatcher.h>
#include <stdatomic.h>
#include <string.h>

#define HCI_EVT_LE_META 0x3E
#define HCI_SUBEVT_ADV_REPORT 0x02
#define SCAN_INTERVAL 96
#define SCAN_WINDOW 48

struct BleScan {
    FuriMutex* mutex;
    GapSvcEventHandler* handler;
    bool active;
    bool radio_owned;
    bool restore_advertising;
    BleScanCore core;
    BleScanQueue queue;
    _Atomic uint32_t received;
    _Atomic uint32_t processed;
    _Atomic uint32_t scan_responses;
    _Atomic uint32_t malformed;
    _Atomic uint32_t dropped;
    _Atomic uint32_t ignored;
};

static BleEventAckStatus ble_scan_event_handler(void* event, void* context) {
    BleScan* scan = context;
    const uint8_t* packet = event;
    if(packet[1] != HCI_EVT_LE_META || packet[2] < 2 || packet[3] != HCI_SUBEVT_ADV_REPORT)
        return BleEventNotAck;
    size_t end = 3u + packet[2];
    size_t pos = 5;
    uint8_t reports = packet[4];
    atomic_fetch_add_explicit(&scan->received, reports, memory_order_relaxed);
    for(uint8_t i=0; i<reports; i++) {
        BleLegacyReport report;
        size_t consumed = 0;
        if(pos > end || !ble_scan_decode_legacy(&packet[pos], end-pos, &report, &consumed)) {
            atomic_fetch_add_explicit(&scan->malformed, reports - i, memory_order_relaxed);
            break; // no reliable boundary for following reports
        }
        report.tick = furi_get_tick();
        if(report.event_type == 4)
            atomic_fetch_add_explicit(&scan->scan_responses, 1, memory_order_relaxed);
        if(report.rssi != 127) {
            if(!ble_scan_queue_push(&scan->queue, &report))
                atomic_fetch_add_explicit(&scan->dropped, 1, memory_order_relaxed);
        } else atomic_fetch_add_explicit(&scan->ignored, 1, memory_order_relaxed);
        pos += consumed;
    }
    return BleEventAckFlowEnable;
}

BleScan* ble_scan_alloc(void) {
    BleScan* scan = malloc(sizeof(BleScan));
    memset(scan, 0, sizeof(*scan));
    scan->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    return scan;
}

void ble_scan_free(BleScan* scan) {
    ble_scan_stop(scan);
    if(scan->handler) {
        furi_delay_ms(100);
        ble_event_dispatcher_unregister_svc_handler(scan->handler);
    }
    if(scan->radio_owned && scan->restore_advertising) {
        furi_hal_bt_start_advertising();
    }
    furi_mutex_free(scan->mutex);
    free(scan);
}

bool ble_scan_is_supported(void) {
    return furi_hal_bt_is_alive() &&
           (furi_hal_bt_get_radio_stack() == FuriHalBtStackFull ||
            furi_hal_bt_get_radio_stack() == FuriHalBtStackFullExtended);
}

uint8_t ble_scan_start(BleScan* scan, BleScanMode mode) {
    if(scan->active) return 0;
    if(!ble_scan_is_supported()) return BLE_SCAN_UNSUPPORTED;
    if(!scan->handler) scan->handler = ble_event_dispatcher_register_svc_handler(ble_scan_event_handler,scan);
    bool acquired_radio = !scan->radio_owned;
    if(acquired_radio) {
        // STM32WB returns NO_VALID_SLOT (0x82) when the Flipper's own
        // connectable advertising occupies the radio scheduler.
        scan->restore_advertising = furi_hal_bt_is_active();
        if(scan->restore_advertising) furi_hal_bt_stop_advertising();
        scan->radio_owned = true;
    }
    uint8_t status = furi_hal_bt_start_scan(SCAN_INTERVAL, SCAN_WINDOW, mode == BleScanActive);
    scan->active = status == 0;
    if(status != 0 && acquired_radio) {
        if(scan->restore_advertising) furi_hal_bt_start_advertising();
        scan->restore_advertising = false;
        scan->radio_owned = false;
    }
    return status;
}

void ble_scan_stop(BleScan* scan) {
    if(!scan->active) return;
    furi_hal_bt_stop_scan();
    scan->active=false;
}

void ble_scan_poll(BleScan* scan) {
    BleLegacyReport report;
    // Bound one UI tick even when advertising traffic is heavy.
    for(unsigned i=0; i<64 && ble_scan_queue_pop(&scan->queue,&report); i++) {
        furi_check(furi_mutex_acquire(scan->mutex,FuriWaitForever)==FuriStatusOk);
        if(ble_scan_core_accept(&scan->core,&report))
            atomic_fetch_add_explicit(&scan->processed,1,memory_order_relaxed);
        else
            atomic_fetch_add_explicit(&scan->malformed,1,memory_order_relaxed);
        furi_mutex_release(scan->mutex);
    }
}

size_t ble_scan_snapshot(BleScan* scan, BleDevice* out, size_t max, uint32_t max_age_ms) {
    ble_scan_poll(scan);
    uint32_t now=furi_get_tick(), age=furi_ms_to_ticks(max_age_ms);
    size_t n=0;
    furi_check(furi_mutex_acquire(scan->mutex,FuriWaitForever)==FuriStatusOk);
    for(size_t i=0;i<scan->core.count && n<max;i++) {
        const BleDevice* dev=&scan->core.devices[i];
        if(now-dev->last_seen>age) continue;
        size_t j=n++;
        while(j>0 && out[j-1].rssi_avg<dev->rssi_avg) { out[j]=out[j-1]; j--; }
        out[j]=*dev;
    }
    furi_mutex_release(scan->mutex);
    return n;
}

uint32_t ble_scan_report_count(BleScan* scan) {
    return atomic_load_explicit(&scan->processed,memory_order_relaxed);
}

void ble_scan_get_metrics(BleScan* scan, BleScanMetrics* out) {
    out->received=atomic_load_explicit(&scan->received,memory_order_relaxed);
    out->processed=atomic_load_explicit(&scan->processed,memory_order_relaxed);
    out->scan_responses=atomic_load_explicit(&scan->scan_responses,memory_order_relaxed);
    out->malformed=atomic_load_explicit(&scan->malformed,memory_order_relaxed);
    out->dropped=atomic_load_explicit(&scan->dropped,memory_order_relaxed);
    out->ignored=atomic_load_explicit(&scan->ignored,memory_order_relaxed);
    furi_check(furi_mutex_acquire(scan->mutex,FuriWaitForever)==FuriStatusOk);
    out->evicted=scan->core.evicted;
    furi_mutex_release(scan->mutex);
}
