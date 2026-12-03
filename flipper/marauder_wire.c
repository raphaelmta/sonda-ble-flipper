#include "marauder_wire.h"
#include <string.h>

uint16_t sonda_wire_crc(const char* bytes, size_t len) {
    uint16_t crc = 0xffff;
    for(size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)(uint8_t)bytes[i] << 8;
        for(unsigned bit = 0; bit < 8; bit++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}

static int nibble(char c) {
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool field(const char** at, const char* end, size_t digits, uint32_t* value) {
    if((size_t)(end - *at) < digits) return false;
    uint32_t n = 0;
    for(size_t i = 0; i < digits; i++) {
        int x = nibble((*at)[i]);
        if(x < 0) return false;
        n = (n << 4) | (unsigned)x;
    }
    *at += digits;
    if(*at >= end || **at != ',') return false;
    ++*at;
    *value = n;
    return true;
}

bool sonda_wire_parse(const char* line, size_t len, SondaWireReport* out) {
    if(!line || !out || len < 47 || len > SONDA_WIRE_LINE_MAX || memcmp(line, "SB1,", 4)) return false;
    const char* end = line + len;
    const char* star = memchr(line, '*', len);
    if(!star || end - star != 5) return false;
    uint32_t given = 0;
    for(const char* p = star + 1; p < end; p++) {
        int n = nibble(*p);
        if(n < 0) return false;
        given = (given << 4) | (unsigned)n;
    }
    if(sonda_wire_crc(line, star - line) != given) return false;
    SondaWireReport r = {0};
    const char* p = line + 4;
    uint32_t n = 0;
    if(!field(&p, star, 2, &n) || n & ~15u) return false;
    r.flags = n;
    if(star - p < 13 || p[12] != ',') return false;
    for(int i = 5; i >= 0; i--) {
        int hi = nibble(*p++), lo = nibble(*p++);
        if(hi < 0 || lo < 0) return false;
        r.addr[i] = (hi << 4) | lo;
    }
    p++;
    if(!field(&p, star, 2, &n) || n > 3) return false;
    r.addr_type = n;
    if(!field(&p, star, 2, &n)) return false;
    r.sid = n;
    if(!field(&p, star, 2, &n)) return false;
    r.primary_phy = n;
    if(!field(&p, star, 2, &n)) return false;
    r.secondary_phy = n;
    if(!field(&p, star, 2, &n)) return false;
    r.tx_power = (int8_t)n;
    if(!field(&p, star, 2, &n)) return false;
    r.rssi = (int8_t)n;
    if(!field(&p, star, 2, &n) || n > 2) return false;
    r.data_status = n;
    if(!field(&p, star, 4, &n)) return false;
    r.original_len = n;
    if(!field(&p, star, 4, &n) || n > SONDA_EXT_DATA_MAX || n > r.original_len) return false;
    r.data_len = n;
    if(r.data_len < r.original_len && r.data_status != 2) return false;
    if((size_t)(star - p) != (size_t)r.data_len * 2) return false;
    for(size_t i = 0; i < r.data_len; i++) {
        int hi = nibble(*p++), lo = nibble(*p++);
        if(hi < 0 || lo < 0) return false;
        r.data[i] = (hi << 4) | lo;
    }
    *out = r;
    return true;
}
