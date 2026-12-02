#pragma once
#include <stddef.h>
#include <stdint.h>
void sonda_ble_sha256(const uint8_t* data, size_t len, uint8_t out[32]);
