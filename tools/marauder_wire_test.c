#include "marauder_wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void frame(char* out, size_t cap, const char* body) {
    snprintf(out, cap, "%s*%04X", body, sonda_wire_crc(body, strlen(body)));
}

int main(void) {
    char line[SONDA_WIRE_LINE_MAX + 8];
    const char* body = "SB1,02,AABBCC123456,01,03,01,02,7F,C4,00,0006,0006,050947616C61";
    frame(line, sizeof(line), body);
    SondaWireReport report;
    assert(sonda_wire_parse(line, strlen(line), &report));
    assert(report.addr[0] == 0x56 && report.addr[5] == 0xAA);
    assert(report.data_len == 6 && report.data[1] == 9 && report.rssi == -60);
    line[10] = 'F';
    assert(!sonda_wire_parse(line, strlen(line), &report));
    frame(line, sizeof(line), "SB1,00,AABBCC123456,01,03,01,02,7F,C4,00,0007,0006,050947616C61");
    assert(!sonda_wire_parse(line, strlen(line), &report));
    frame(line, sizeof(line), "SB1,00,AABBCC123456,01,03,01,02,7F,C4,02,0007,0006,050947616C61");
    assert(sonda_wire_parse(line, strlen(line), &report));
    frame(line, sizeof(line), "SB1,00,AABBCC123456,01,03,01,02,7F,C4,02,0201,0201,");
    assert(!sonda_wire_parse(line, strlen(line), &report));
    puts("marauder_wire_test ok");
}
