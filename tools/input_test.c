#include "app_i.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { checks++; if(!(x)) { printf("FAIL line %d\n", __LINE__); fails++; } } while(0)
static int connect_calls, read_calls, read_long_calls, resume_calls, write_calls, desc_write_calls;
static int pair_calls, passkey_calls, confirm_calls;
static uint32_t last_passkey;
static BleDevice on_air;
static bool available;
static uint32_t last_snapshot_age;
static BleScannerApp app;
static int stub_gatt, stub_scan;
uint32_t furi_get_tick(void) { return 1000; }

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
bool ble_gatt_write(BleGatt* g, const uint8_t* data, uint8_t len, bool no_rsp) {
    UNUSED(g); UNUSED(no_rsp); if(len && data) write_calls++; return true;
}
bool ble_gatt_write_descriptor(BleGatt* g, uint16_t handle, const uint8_t* data, uint8_t len) {
    UNUSED(g); if(handle && data && len) desc_write_calls++; return true;
}
bool ble_gatt_set_notify(BleGatt* g, uint8_t mode) { UNUSED(g); UNUSED(mode); return true; }
bool ble_gatt_pair_begin(BleGatt* g, BlePairMode mode, bool bonding) {
    UNUSED(g); UNUSED(mode); UNUSED(bonding); pair_calls++; return true;
}
bool ble_gatt_pair_passkey(BleGatt* g, uint32_t code) { UNUSED(g); passkey_calls++; last_passkey=code; return true; }
bool ble_gatt_pair_confirm(BleGatt* g, bool yes) { UNUSED(g); UNUSED(yes); confirm_calls++; return true; }
void ble_gatt_pair_cancel(BleGatt* g) { UNUSED(g); }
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
    app.model.gatt.state=BleGattStateReady;
    app.model.gatt.services_done=true;
    app.model.gatt.service_count=1;
    ev(InputKeyLeft,InputTypeShort);
    CHECK(app.model.screen==BleScreenPairOptions);
    ev(InputKeyRight,InputTypeShort);
    CHECK(app.model.pair_bond);
    ev(InputKeyDown,InputTypeShort);
    ev(InputKeyDown,InputTypeShort);
    CHECK(app.model.pair_option==BlePairEnterPasskey);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenPairConfirm && pair_calls==0);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenPairStatus && pair_calls==1);
    app.model.gatt.pair_state=1; app.model.gatt.pair_enter=true;
    ev(InputKeyUp,InputTypeShort);
    ev(InputKeyOk,InputTypeShort);
    CHECK(passkey_calls==1 && last_passkey==100000);
    app.model.gatt.pair_enter=false; app.model.gatt.pair_confirm=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(confirm_calls==1);
    app.model.screen=BleScreenServices;
    ev(InputKeyRight,InputTypeShort);
    CHECK(app.model.screen==BleScreenDumpConfirm && !app.model.dump_active);
    ev(InputKeyBack,InputTypeShort);
    CHECK(app.model.screen==BleScreenServices);
    ev(InputKeyRight,InputTypeShort); ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenDumpProgress && app.model.dump_active);
    ev(InputKeyBack,InputTypeShort);
    CHECK(app.model.screen==BleScreenDetail && !app.model.dump_active);
    app.model.screen=BleScreenValue; app.model.gatt.state=BleGattStateReady;
    app.model.gatt.char_count=1; app.model.gatt.chars[0].props=BLE_GATT_PROP_READ|BLE_GATT_PROP_WRITE;
    ev(InputKeyOk,InputTypeLong);
    CHECK(read_calls==0);
    CHECK(app.save_requested);
    app.save_requested=false;
    ev(InputKeyRight,InputTypeShort);
    CHECK(app.model.screen==BleScreenWriteActions && write_calls==0);
    app.model.gatt.value_handle=0x25;
    app.model.gatt.chars[0].value_handle=0x25;
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenWriteEdit && write_calls==0);
    ev(InputKeyUp,InputTypeShort);
    CHECK(app.model.write_bytes[0]==0x10);
    ev(InputKeyBack,InputTypeShort);
    CHECK(app.model.screen==BleScreenWriteActions && app.model.write_bytes[0]==0 && write_calls==0);
    ev(InputKeyOk,InputTypeShort);
    ev(InputKeyOk,InputTypeLong);
    CHECK(app.model.screen==BleScreenWriteConfirm && write_calls==0);
    ev(InputKeyBack,InputTypeShort);
    CHECK(app.model.screen==BleScreenWriteEdit && write_calls==0);
    ev(InputKeyOk,InputTypeLong);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenValue && write_calls==1 && desc_write_calls==0);
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_calls==1);
    app.model.gatt.truncated=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_long_calls==1);
    app.model.gatt.error=0x05;
    app.model.gatt.error_source=BleGattErrorAtt;
    ev(InputKeyOk,InputTypeShort);
    CHECK(read_calls==1 && read_long_calls==1);
    app.model.screen=BleScreenDetail;
    ev(InputKeyOk,InputTypeLong);
    CHECK(app.model.screen==BleScreenSaveConfirm && !app.save_requested);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.save_requested && app.model.report_status==1);
    app.model.screen=BleScreenDetail;
    app.model.peer.addr[5]=0x00; on_air=app.model.peer;
    ev(InputKeyRight,InputTypeShort);
    CHECK(app.model.screen==BleScreenAutoConfirm && !app.auto_target.active);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenDetail && !app.auto_target.active);
    app.model.peer.addr[5]=0xC0; on_air=app.model.peer;
    ev(InputKeyRight,InputTypeShort); ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenList && app.auto_target.active);
    CHECK(app.profile_save_requested && app.model.auto_profile_active);
    ev(InputKeyRight,InputTypeLong);
    CHECK(!app.auto_target.active && !app.model.auto_profile_active);
    app.model.screen=BleScreenMode; app.model.scan_mode=BleScanActive;
    ev(InputKeyDown,InputTypeShort);
    CHECK(app.model.scan_mode==BleScanMarauder);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenList && resume_calls==4);
    app.model.screen=BleScreenDetail; app.model.peer.external=true;
    app.model.peer.connectable=true;
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenDetail && connect_calls==1);
    ev(InputKeyRight,InputTypeShort);
    CHECK(app.model.screen==BleScreenDetail && !app.auto_target.active);
    app.model.screen=BleScreenMode; app.model.scan_mode=BleScanMarauder;
    ev(InputKeyDown,InputTypeShort);
    CHECK(app.model.scan_mode==BleScanMarauderUsb);
    ev(InputKeyOk,InputTypeShort);
    CHECK(app.model.screen==BleScreenList && resume_calls==5);
    printf("%d checks, %d failed\n",checks,fails);
    return fails?1:0;
}
