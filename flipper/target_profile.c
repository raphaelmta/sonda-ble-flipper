#include "target_profile.h"
#include <string.h>

bool ble_target_profile_set(BleTargetProfile* p, const BleDevice* selected) {
    if(!p || !selected || !selected->connectable) return false;
    // Public or static random only. A private address can rotate to another identity.
    if(selected->addr_type != 0 &&
       !(selected->addr_type == 1 && (selected->addr[5] & 0xC0) == 0xC0)) return false;
    memset(p, 0, sizeof(*p));
    memcpy(p->addr, selected->addr, sizeof(p->addr));
    p->addr_type = selected->addr_type;
    p->active = true;
    return true;
}

bool ble_target_profile_matches(const BleTargetProfile* p, const BleDevice* seen, uint32_t now,
                                uint32_t fresh_ticks) {
    return p && seen && p->active && p->failures < 3 && seen->connectable &&
           seen->addr_type == p->addr_type && !memcmp(seen->addr, p->addr, 6) &&
           now - seen->last_seen <= fresh_ticks &&
           (int32_t)(now - p->next_tick) >= 0;
}

void ble_target_profile_failed(BleTargetProfile* p, uint32_t now, uint32_t tick_per_second) {
    if(!p || !p->active) return;
    if(p->failures < 3) p->failures++;
    if(p->failures >= 3) p->active = false;
    else p->next_tick = now + (5u << (p->failures - 1)) * tick_per_second;
}
