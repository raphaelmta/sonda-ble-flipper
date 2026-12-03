#include "target_profile.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    BleDevice d={.connectable=true,.last_seen=100};
    BleTargetProfile p={0};
    d.addr[0]=0xAA;
    assert(ble_target_profile_set(&p,&d));
    assert(ble_target_profile_matches(&p,&d,110,15));
    d.addr[0]=0xBB;
    assert(!ble_target_profile_matches(&p,&d,110,15));
    d.addr[0]=0xAA; d.addr_type=1;
    assert(!ble_target_profile_matches(&p,&d,110,15));
    d.addr_type=0;
    assert(!ble_target_profile_matches(&p,&d,116,15));
    ble_target_profile_failed(&p,120,1000);
    assert(!ble_target_profile_matches(&p,&d,121,15));
    d.last_seen=5120;
    assert(ble_target_profile_matches(&p,&d,5120,15));
    ble_target_profile_failed(&p,5120,1000);
    ble_target_profile_failed(&p,15120,1000);
    assert(!p.active);
    d.addr_type=1; d.addr[5]=0x40;
    assert(!ble_target_profile_set(&p,&d));
    d.addr[5]=0xC0;
    assert(ble_target_profile_set(&p,&d));
    puts("target_profile_test ok");
}
