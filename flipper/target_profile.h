#pragma once

#include "scan.h"

typedef struct {
    uint8_t addr[6];
    uint8_t addr_type;
    bool active;
    uint8_t failures;
    uint32_t next_tick;
} BleTargetProfile;

bool ble_target_profile_set(BleTargetProfile* p, const BleDevice* selected);
bool ble_target_profile_matches(const BleTargetProfile* p, const BleDevice* seen, uint32_t now,
                                uint32_t fresh_ticks);
void ble_target_profile_failed(BleTargetProfile* p, uint32_t now, uint32_t tick_per_second);
