#include "gatt_i.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static BleGatt g;
static uint8_t config_io, config_mitm, config_bond;
static uint8_t config_status, command_status;
static uint32_t now=100;
static unsigned configured, restored, commands;
static uint16_t opcode;
static uint8_t params[16], params_len;

void ble_gatt_lock(BleGatt* x) { (void)x; }
void ble_gatt_unlock(BleGatt* x) { (void)x; }
void ble_gatt_disconnect(BleGatt* x) { (void)x; }
uint32_t furi_get_tick(void) { return now; }
uint32_t furi_ms_to_ticks(uint32_t ms) { return ms; }
uint32_t furi_hal_random_get(void) { return 7654321; }
uint8_t furi_hal_bt_pairing_configure(uint8_t io, bool mitm, bool bond) {
    configured++; config_io=io; config_mitm=mitm; config_bond=bond; return config_status;
}
void furi_hal_bt_pairing_restore(void) { restored++; }
uint8_t furi_hal_bt_hci_command(uint16_t op, const void* p, uint8_t n, void* r, uint8_t rn) {
    (void)r; (void)rn; commands++; opcode=op; params_len=n; memcpy(params,p,n); return command_status;
}
static void reset(void) {
    memset(&g,0,sizeof(g)); g.conn_handle=0x0040; g.info.state=BleGattStateReady;
    configured=restored=commands=0; config_status=command_status=0; now=100;
}
int main(void) {
    reset();
    assert(ble_gatt_pair_begin(&g,BlePairJustWorks,false));
    assert(configured==1 && config_io==3 && !config_mitm && !config_bond);
    assert(commands==1 && opcode==0xFC9F && params_len==3);
    assert(!memcmp(params,(const uint8_t[]){0x40,0,1},3));
    assert(g.info.pair_state==1 && g.pair_configured);
    assert(!ble_gatt_pair_begin(&g,BlePairJustWorks,false));

    reset();
    assert(ble_gatt_pair_begin(&g,BlePairEnterPasskey,true));
    assert(config_io==2 && config_mitm && config_bond);
    g.passkey_pending=true;
    assert(!ble_gatt_pair_passkey(&g,1000000));
    assert(ble_gatt_pair_passkey(&g,123456));
    assert(opcode==0xFC88 && params_len==6);
    assert(!memcmp(params,(const uint8_t[]){0x40,0,0x40,0xE2,0x01,0},6));
    assert(!g.passkey_pending);

    reset();
    assert(ble_gatt_pair_begin(&g,BlePairCompareNumber,true));
    g.info.pair_confirm=true;
    assert(ble_gatt_pair_confirm(&g,false));
    assert(opcode==0xFCA5 && params_len==3 && params[2]==0);

    reset(); command_status=0x91;
    assert(!ble_gatt_pair_begin(&g,BlePairShowPasskey,true));
    assert(restored==1 && g.info.pair_state==3);
    reset(); config_status=0x91;
    assert(!ble_gatt_pair_begin(&g,BlePairShowPasskey,true));
    assert(restored==0 && commands==0 && g.info.pair_state==3);

    reset();
    assert(ble_gatt_pair_begin(&g,BlePairShowPasskey,true));
    g.passkey_pending=true;
    ble_gatt_pair_maintain(&g);
    assert(g.info.pair_show && g.info.pair_numeric==654321);
    assert(opcode==0xFC88 && !g.passkey_pending);
    g.info.pair_state=2;
    ble_gatt_pair_maintain(&g);
    assert(restored==1 && !g.pair_configured);

    reset();
    assert(ble_gatt_pair_begin(&g,BlePairJustWorks,false));
    now=30101;
    ble_gatt_pair_maintain(&g);
    assert(g.info.pair_state==3 && restored==1);

    reset();
    assert(ble_gatt_pair_begin(&g,BlePairJustWorks,false));
    g.passkey_pending=true;
    ble_gatt_pair_maintain(&g);
    assert(g.info.pair_state==3 && restored==1);

    puts("gatt_pairing_test ok");
}
