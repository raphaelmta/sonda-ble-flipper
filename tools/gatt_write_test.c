#include "gatt_i.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static BleGatt g;
static unsigned commands;
static uint16_t opcode;
static uint8_t params[40], params_len;
static BleGattState sent_state;
void ble_gatt_lock(BleGatt* gatt) { (void)gatt; }
void ble_gatt_unlock(BleGatt* gatt) { (void)gatt; }
bool ble_gatt_command(BleGatt* gatt, BleGattState state, uint16_t op,
                      const uint8_t* data, uint8_t len) {
    commands++; opcode=op; params_len=len; sent_state=state;
    memcpy(params,data,len); gatt->info.state=state; return true;
}
static void reset(void) {
    memset(&g,0,sizeof(g)); commands=0; opcode=0; params_len=0;
    g.conn_handle=0x0040; g.info.state=BleGattStateReady;
    g.info.char_count=1; g.info.value_handle=0x0025;
    g.info.chars[0].value_handle=0x0025;
}
int main(void) {
    const uint8_t value[]={0xDE,0xAD};
    reset(); g.info.chars[0].props=BLE_GATT_PROP_WRITE;
    g.info.pair_encrypted=true;
    assert(ble_gatt_write(&g,value,sizeof(value),false));
    assert(g.info.write_encrypted);
    assert(commands==1 && opcode==0xFD1C && params_len==7 && sent_state==BleGattStateBusy);
    assert(!memcmp(params,(const uint8_t[]){0x40,0,0x25,0,2,0xDE,0xAD},7));
    assert(g.info.write_pending && !g.info.write_confirmed);

    reset(); g.info.chars[0].props=BLE_GATT_PROP_WRITE_NR;
    assert(ble_gatt_write(&g,value,sizeof(value),true));
    assert(commands==1 && opcode==0xFD23 && sent_state==BleGattStateReady);
    assert(g.info.write_done && !g.info.write_confirmed);

    reset(); g.info.chars[0].props=BLE_GATT_PROP_READ;
    assert(!ble_gatt_write(&g,value,sizeof(value),false) && commands==0);
    g.info.pair_encrypted=true;
    assert(ble_gatt_read(&g) && g.info.read_attempted && g.info.read_encrypted);
    reset(); g.info.chars[0].props=BLE_GATT_PROP_WRITE;
    g.info.state=BleGattStateBusy;
    assert(!ble_gatt_write(&g,value,sizeof(value),false) && commands==0);

    reset(); g.info.desc_count=1; g.info.descs[0].handle=0x0026;
    assert(ble_gatt_write_descriptor(&g,0x0026,value,sizeof(value)));
    assert(opcode==0xFD21 && params_len==7);
    assert(!memcmp(params,(const uint8_t[]){0x40,0,0x26,0,2,0xDE,0xAD},7));
    reset();
    assert(!ble_gatt_write_descriptor(&g,0x0026,value,sizeof(value)) && commands==0);
    puts("gatt_write_test ok");
}
