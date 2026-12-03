#include "report.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static size_t good(void* ctx,const char* bytes,size_t n) { (void)ctx;(void)bytes;return n; }
static size_t short_write(void* ctx,const char* bytes,size_t n) { (void)ctx;(void)bytes;return n ? n-1 : 0; }
int main(void) {
    char out[2048];
    SondaBleSession s={.session_id=42,.duration_ms=1000,.scan_status=0,
        .metrics={.received=7,.processed=6,.scan_responses=2,.malformed=1,.dropped=0,.evicted=0}};
    SondaBleObservation o={.session_id=42,.device_id="selected-1",.uuid="180F",
        .source="advertisement",.rssi=-55,.reason="quoted \" and newline\n",.status="observacao"};
    size_t n=sonda_ble_json_session(out,sizeof(out),&s);
    assert(n && strstr(out,"\"scan_mode\":\"passivo\"") && strstr(out,"\"malformed\":1"));
    assert(strstr(out,"\"schema\":2"));
    assert(strstr(out,"\"scan_responses\":2"));
    s.scan_mode=BleScanActive;
    n=sonda_ble_json_session(out,sizeof(out),&s);
    assert(n && strstr(out,"\"scan_mode\":\"ativo\""));
    const uint8_t manufacturer[]={0xDE,0xAD};
    const uint8_t value[]={0x00,0xFF};
    const uint8_t adv[]={0x02,0x01,0x06};
    o.address[0]=6; o.address[1]=5; o.address[2]=4;
    o.address[3]=3; o.address[4]=2; o.address[5]=1;
    o.name="A\"B"; o.name_source="advertisement";
    o.manufacturer_present=true; o.manufacturer_id=0x004C;
    o.manufacturer_data=manufacturer; o.manufacturer_len=sizeof(manufacturer);
    o.value=value; o.value_bytes_len=sizeof(value); o.value_handle=0x0025;
    o.adv_data=adv; o.adv_len=sizeof(adv);
    o.security="unpaired";
    o.scan_response=true;
    n=sonda_ble_json_observation(out,sizeof(out),&o);
    assert(n && strstr(out,"\"scan_response\":true"));
    assert(n && strstr(out,"\\\"") && strstr(out,"\\u000a"));
    assert(strstr(out,"\"address\":\"01:02:03:04:05:06\""));
    assert(strstr(out,"\"name\":\"A\\\"B\""));
    assert(strstr(out,"\"manufacturer_id\":76"));
    assert(strstr(out,"\"manufacturer_data_hex\":\"DEAD\""));
    assert(strstr(out,"\"value_hex\":\"00FF\""));
    assert(strstr(out,"\"ad_data_hex\":\"020106\""));
    o.error_source="stack"; o.error_code=0x91; o.att_error=0;
    n=sonda_ble_json_observation(out,sizeof(out),&o);
    assert(n && strstr(out,"\"error_source\":\"stack\""));
    assert(strstr(out,"\"error_code\":145") && strstr(out,"\"att_error\":0"));
    o.write_attempted=true; o.write_done=true; o.write_confirmed=true;
    n=sonda_ble_json_observation(out,sizeof(out),&o);
    assert(n && strstr(out,"\"write_confirmed\":true"));
    char tiny[8]={0x7f};
    assert(!sonda_ble_json_observation(tiny,sizeof(tiny),&o) && tiny[0]==0x7f);
    assert(sonda_ble_write_report(good,NULL,&s,&o));
    assert(!sonda_ble_write_report(short_write,NULL,&s,&o));
    uint8_t long_value[512]; memset(long_value, 0xA5, sizeof(long_value));
    o.value=long_value; o.value_bytes_len=sizeof(long_value); o.value_len=sizeof(long_value);
    assert(sonda_ble_write_report(good,NULL,&s,&o));
    puts("report_test ok");
}
