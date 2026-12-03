#include "scan_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    BleScanCore core={0}; BleLegacyReport r={0};
    r.data_len=3; r.data[0]=2; r.data[1]=1; r.data[2]=6;
    for(int i=0;i<BLE_SCAN_MAX_DEVICES;i++) {
        r.addr[0]=i; r.tick=i+1;
        assert(ble_scan_core_accept(&core,&r));
    }
    assert(core.count==BLE_SCAN_MAX_DEVICES && core.evicted==0);
    r.addr[0]=33; r.tick=100;
    assert(ble_scan_core_accept(&core,&r));
    assert(core.count==BLE_SCAN_MAX_DEVICES && core.evicted==1);
    // Random address rotation is a separate observed address.
    r.addr_type=1; r.addr[0]=33; r.tick=101;
    assert(ble_scan_core_accept(&core,&r));
    assert(core.evicted==2);
    // A scan response is merged into the same address and can supply a name.
    BleScanCore response_core={0};
    BleLegacyReport adv={0};
    adv.addr[0]=0x42; adv.event_type=0; adv.rssi=-55; adv.tick=1;
    adv.data_len=3; adv.data[0]=2; adv.data[1]=1; adv.data[2]=6;
    assert(ble_scan_core_accept(&response_core,&adv));
    assert(response_core.count==1 && !response_core.devices[0].scan_rsp);
    assert(response_core.devices[0].adv_data_len==3);
    adv.event_type=4; adv.tick=2;
    const uint8_t name[]={5,9,'T','e','s','t'};
    adv.data_len=sizeof(name); memcpy(adv.data,name,sizeof(name));
    assert(ble_scan_core_accept(&response_core,&adv));
    assert(response_core.count==1 && response_core.devices[0].scan_rsp);
    assert(!strcmp(response_core.devices[0].name,"Test"));
    assert(response_core.devices[0].adv_data_len==3);
    assert(response_core.devices[0].scan_rsp_data_len==sizeof(name));
    assert(!memcmp(response_core.devices[0].adv_data,"\x02\x01\x06",3));
    assert(!memcmp(response_core.devices[0].scan_rsp_data,name,sizeof(name)));
    puts("scan_core_test ok");
}
