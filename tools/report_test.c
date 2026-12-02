#include "report.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static size_t good(void* ctx,const char* bytes,size_t n) { (void)ctx;(void)bytes;return n; }
static size_t short_write(void* ctx,const char* bytes,size_t n) { (void)ctx;(void)bytes;return n ? n-1 : 0; }
int main(void) {
    char out[768];
    SondaBleSession s={.session_id=42,.duration_ms=1000,.scan_status=0,
        .metrics={.received=7,.processed=6,.scan_responses=2,.malformed=1,.dropped=0,.evicted=0}};
    SondaBleObservation o={.session_id=42,.device_id="selected-1",.uuid="180F",
        .source="advertisement",.rssi=-55,.reason="quoted \" and newline\n",.status="observacao"};
    size_t n=sonda_ble_json_session(out,sizeof(out),&s);
    assert(n && strstr(out,"\"scan_mode\":\"passivo\"") && strstr(out,"\"malformed\":1"));
    assert(strstr(out,"\"scan_responses\":2"));
    s.scan_mode=BleScanActive;
    n=sonda_ble_json_session(out,sizeof(out),&s);
    assert(n && strstr(out,"\"scan_mode\":\"ativo\""));
    o.scan_response=true;
    n=sonda_ble_json_observation(out,sizeof(out),&o);
    assert(n && strstr(out,"\"scan_response\":true"));
    assert(n && strstr(out,"\\\"") && strstr(out,"\\u000a"));
    assert(!strstr(out,"mac") && !strstr(out,"raw_value"));
    char tiny[8]={0x7f};
    assert(!sonda_ble_json_observation(tiny,sizeof(tiny),&o) && tiny[0]==0x7f);
    assert(sonda_ble_write_report(good,NULL,&s,&o));
    assert(!sonda_ble_write_report(short_write,NULL,&s,&o));
    puts("report_test ok");
}
