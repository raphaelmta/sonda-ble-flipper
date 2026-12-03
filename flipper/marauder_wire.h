#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SONDA_EXT_DATA_MAX 255
#define SONDA_WIRE_LINE_MAX (128 + SONDA_EXT_DATA_MAX * 2)

typedef struct {
    uint8_t flags; // 1 legacy, 2 connectable, 4 scannable, 8 scan response
    uint8_t addr[6]; // controller byte order
    uint8_t addr_type;
    uint8_t sid;
    uint8_t primary_phy;
    uint8_t secondary_phy;
    int8_t tx_power;
    int8_t rssi;
    uint8_t data_status; // 0 complete, 1 incomplete, 2 truncated
    uint16_t original_len;
    uint16_t data_len;
    uint8_t data[SONDA_EXT_DATA_MAX];
} SondaWireReport;

uint16_t sonda_wire_crc(const char* bytes, size_t len);
bool sonda_wire_parse(const char* line, size_t len, SondaWireReport* report);
