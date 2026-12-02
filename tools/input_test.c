#include "app_i.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { checks++; if(!(x)) { printf("FAIL line %d\n", __LINE__); fails++; } } while(0)
static int connect_calls, read_calls, read_long_calls, resume_calls;
static BleDevice on_air;
static bool available;
static uint32_t last_snapshot_age;
static BleScannerApp app;
static int stub_gatt, stub_scan;

size_t ble_scan_snapshot(BleScan* scan, BleDevice* out, size_t max, uint32_t age) {
    UNUSED(scan); last_snapshot_age=age;
    if(!available || !max) return 0;
    out[0] = on_air;
    return 1;
}
void ble_scan_stop(BleScan* s) { UNUSED(s); }
void ble_scanner_scan_resume(BleScannerApp* a) { UNUSED(a); resume_calls++; }
void ble_scanner_select(BleScannerApp* a, uint8_t i) { a->model.selected = i; }
bool ble_gatt_connect(BleGatt* g, const BleDevice* d) { UNUSED(g); UNUSED(d); connect_calls++; return true; }
void ble_gatt_disconnect(BleGatt* g) { UNUSED(g); }
bool ble_gatt_discover_services(BleGatt* g) { UNUSED(g); return true; }
bool ble_gatt_discover_chars(BleGatt* g, uint8_t i) { UNUSED(g); UNUSED(i); return true; }
void ble_gatt_select(BleGatt* g, uint8_t i) { UNUSED(g); UNUSED(i); }
bool ble_gatt_read(BleGatt* g) { UNUSED(g); read_calls++; return true; }
bool ble_gatt_read_long(BleGatt* g) { UNUSED(g); read_long_calls++; return true; }
void ble_gatt_snapshot(BleGatt* g, BleGattInfo* out) { UNUSED(g); UNUSED(out); }
static bool ev(InputKey key, InputType type) {
    InputEvent e = {.key = key, .type = type};
    return ble_scanner_handle_input(&app, &e);
}
int main(void) {
    int checks=0, fails=0;
    memset(&app,0,sizeof(app));
    app.gatt=(BleGatt*)&stub_gatt; app.scan=(BleScan*)&stub_scan;
    app.model.radio_confirmation_needed=true;
    app.model.screen=BleScreenMode;
    CHECK(!ev(InputKeyBack,InputTypeShort) && resume_calls==0);
    app.model.screen=BleScreenMode;
    CHECK(app.model.scan_mode==BleScanPassive);
    CHECK(ev(InputKeyDown,InputTypeShort));
    CHECK(app.model.scan_mode==BleScanActive && resume_calls==0);
    CHECK(ev(InputKeyOk,InputTypeShort));
    CHECK(app.model.screen==BleScreenRadioConfirm && resume_calls==0);
    app.model.screen=BleScreenRadioConfirm;
    CHECK(!ev(InputKeyBack,InputTypeShort) && resume_calls==0);
    app.model.screen=BleScreenRadioConfirm;
    CHECK(ev(InputKeyOk,InputTypeShort));
    CHECK(app.model.screen==BleScreenList && resume_calls==1);
    CHECK(app.model.scan_mode==BleScanActive);
    app.model.scanning=false; app.model.count=0;
    ev(InputKeyOk,InputTypeShort);
    CHECK(resume_calls==2);
    app.model.scanning=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(resume_calls==2);
    app.model.screen=BleScreenDetail;
    app.model.peer.connectable=true;
    app.model.peer.addr_type=1;
    app.model.peer.addr[0]=0xAA;
    app.has_selection=true; app.selected_addr_type=1; app.selected_addr[0]=0xAA;
    on_air=app.model.peer; available=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenConfirm && connect_calls==0);
    ev(InputKeyBack,InputTypeShort);
    CHECK(app.model.screen==BleScreenDetail && connect_calls==0);
    ev(InputKeyOk,InputTypeShort);
    available=false; ev(InputKeyOk,InputTypeShort);
    CHECK(connect_calls==0 && app.model.screen==BleScreenDetail);
    available=true; ev(InputKeyOk,InputTypeShort);
    CHECK(last_snapshot_age==15000);
    on_air.addr_type=0; ev(InputKeyOk,InputTypeShort);
    CHECK(connect_calls==0);
    on_air.addr_type=1; ev(InputKeyOk,InputTypeShort); ev(InputKeyOk,InputTypeShort);
    CHECK(connect_calls==1 && app.model.screen==BleScreenServices);
    app.model.screen=BleScreenValue; app.model.gatt.state=BleGattStateReady;
    app.model.gatt.char_count=1; app.model.gatt.chars[0].props=BLE_GATT_PROP_READ|BLE_GATT_PROP_WRITE;
    ev(InputKeyOk,InputTypeLong);
    CHECK(read_calls==0);
    CHECK(app.save_requested);
    app.save_requested=false;
    ev(InputKeyRight,InputTypeShort);
    CHECK(read_calls==0);
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_calls==1);
    app.model.gatt.truncated=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_long_calls==1);
    app.model.gatt.error=0x05;
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_calls==1 && read_long_calls==1);
    app.model.screen=BleScreenDetail;
    ev(InputKeyOk,InputTypeLong);
    CHECK(app.model.screen==BleScreenSaveConfirm && !app.save_requested);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.save_requested && app.model.report_status==1);
    printf("%d checks, %d failed\n",checks,fails);
    return fails?1:0;
}
