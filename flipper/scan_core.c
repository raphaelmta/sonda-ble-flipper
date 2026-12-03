#include "scan_core.h"
#include "adv.h"
#include <string.h>
#define RSSI_ALPHA 0.25f

bool ble_scan_core_accept(BleScanCore* core, const BleLegacyReport* report) {
    if(!core || !report || report->data_len > BLE_LEGACY_DATA_MAX || report->rssi == 127) return false;
    BleDevice* dev = NULL;
    for(size_t i=0;i<core->count;i++) {
        BleDevice* d=&core->devices[i];
        if(d->addr_type==report->addr_type && !memcmp(d->addr,report->addr,6)) { dev=d; break; }
    }
    if(!dev) {
        if(core->count < BLE_SCAN_MAX_DEVICES) dev=&core->devices[core->count++];
        else {
            size_t oldest=0;
            for(size_t i=1;i<core->count;i++)
                if(core->devices[i].last_seen < core->devices[oldest].last_seen) oldest=i;
            dev=&core->devices[oldest];
            core->evicted++;
        }
        memset(dev,0,sizeof(*dev));
        dev->company=BLE_SCAN_NO_COMPANY;
        dev->addr_type=report->addr_type;
        memcpy(dev->addr,report->addr,6);
    }
    if(report->event_type == 4) {
        dev->scan_rsp_data_len = report->data_len;
        memcpy(dev->scan_rsp_data, report->data, report->data_len);
    } else {
        dev->adv_data_len = report->data_len;
        memcpy(dev->adv_data, report->data, report->data_len);
    }
    ble_adv_parse(dev,report->data,report->data_len);
    if(report->event_type<=1) dev->connectable=true;
    if(report->event_type==4) dev->scan_rsp=true;
    dev->rssi=report->rssi;
    dev->rssi_avg=dev->seen_count ? dev->rssi_avg + RSSI_ALPHA*(report->rssi-dev->rssi_avg) : report->rssi;
    dev->seen_count++;
    dev->last_seen=report->tick;
    return true;
}
