#include "report.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char* buf; size_t cap, len; bool ok; } Json;
static void add(Json* j,const char* fmt,...) {
    if(!j->ok) return;
    va_list args; va_start(args,fmt);
    int n=vsnprintf(j->buf+j->len,j->cap-j->len,fmt,args);
    va_end(args);
    if(n<0 || (size_t)n>=j->cap-j->len) { j->ok=false; return; }
    j->len+=(size_t)n;
}
static void quoted(Json* j,const char* str) {
    if(!str) str="";
    add(j,"\"");
    for(const unsigned char* p=(const unsigned char*)str;*p && j->ok;p++) {
        if(*p=='"' || *p=='\\') add(j,"\\%c",*p);
        else if(*p<0x20) add(j,"\\u%04x",*p);
        else if(*p>=0x80) add(j,"\\u%04x",*p);
        else add(j,"%c",*p);
    }
    add(j,"\"");
}
static void hex(Json* j,const uint8_t* bytes,size_t len) {
    if(!bytes && len) { j->ok=false; return; }
    add(j,"\"");
    for(size_t i=0;i<len && j->ok;i++) add(j,"%02X",bytes[i]);
    add(j,"\"");
}
static size_t finish(char* out,size_t cap,Json* j) {
    if(!out || !j->ok || j->len+1>cap) return 0;
    memcpy(out,j->buf,j->len+1);
    return j->len;
}
size_t sonda_ble_json_session(char* out,size_t cap,const SondaBleSession* s) {
    if(!out || !s) return 0;
    char tmp[512]; Json j={tmp,sizeof(tmp),0,true};
    add(&j,"{\"schema\":2,\"type\":\"session\",\"session_id\":%lu,\"scan_mode\":\"%s\",\"coverage\":\"%s\",\"fap_version\":\"0.5\",\"firmware\":\"Momentum d3f89dfe ble_full\",\"duration_ms\":%lu,\"scan_status\":%u,\"received\":%lu,\"processed\":%lu,\"scan_responses\":%lu,\"malformed\":%lu,\"dropped\":%lu,\"ignored\":%lu,\"evicted\":%lu}",
        (unsigned long)s->session_id,s->scan_mode == BleScanMarauderUsb ? "marauder_usb" : s->scan_mode == BleScanMarauder ? "marauder" : s->scan_mode == BleScanActive ? "ativo" : "passivo",s->scan_mode == BleScanMarauderUsb ? "anuncios_ble5_importados" : s->scan_mode == BleScanMarauder ? "anuncios_ble5" : "anuncios_legados",(unsigned long)s->duration_ms,s->scan_status,
        (unsigned long)s->metrics.received,(unsigned long)s->metrics.processed,
        (unsigned long)s->metrics.scan_responses,
        (unsigned long)s->metrics.malformed,(unsigned long)s->metrics.dropped,
        (unsigned long)s->metrics.ignored,
        (unsigned long)s->metrics.evicted);
    return finish(out,cap,&j);
}
size_t sonda_ble_json_observation(char* out,size_t cap,const SondaBleObservation* o) {
    if(!out || !o) return 0;
    if(!out || !o || !cap) return 0;
    char* tmp=malloc(cap);
    if(!tmp) return 0;
    Json j={tmp,cap,0,true};
    add(&j,"{\"schema\":2,\"type\":\"observation\",\"transport\":\"ble\",\"collector\":");
    quoted(&j,o->collector ? o->collector : "flipper");
    add(&j,",\"session_id\":%lu,\"device_id\":",(unsigned long)o->session_id);
    quoted(&j,o->device_id); add(&j,",\"source\":"); quoted(&j,o->source);
    add(&j,",\"uuid\":"); quoted(&j,o->uuid);
    add(&j,",\"address\":\"%02X:%02X:%02X:%02X:%02X:%02X\",\"address_type_raw\":%u,\"name\":",
        o->address[5],o->address[4],o->address[3],o->address[2],o->address[1],o->address[0],o->address_type);
    quoted(&j,o->name);
    add(&j,",\"name_source\":"); quoted(&j,o->name_source);
    add(&j,",\"manufacturer_id\":");
    if(o->manufacturer_present) add(&j,"%u",o->manufacturer_id);
    else add(&j,"null");
    add(&j,",\"manufacturer_data_hex\":"); hex(&j,o->manufacturer_data,o->manufacturer_len);
    add(&j,",\"manufacturer_truncated\":%s,\"ad_data_hex\":",o->manufacturer_truncated?"true":"false");
    hex(&j,o->adv_data,o->adv_len);
    bool external = o->collector && !strcmp(o->collector, "marauder-c5");
    add(&j,",\"advertising\":\"%s\",\"sid\":", external && !o->legacy_advertising ? "extended" : "legacy");
    if(external && o->sid != 0xff) add(&j,"%u",o->sid); else add(&j,"null");
    add(&j,",\"primary_phy\":");
    if(external && o->primary_phy) add(&j,"%u",o->primary_phy); else add(&j,"null");
    add(&j,",\"secondary_phy\":");
    if(external && o->secondary_phy) add(&j,"%u",o->secondary_phy); else add(&j,"null");
    add(&j,",\"tx_power\":");
    if(external && o->tx_power != 127) add(&j,"%d",o->tx_power); else add(&j,"null");
    add(&j,",\"data_status\":");
    if(external) add(&j,"%u",o->data_status); else add(&j,"null");
    add(&j,",\"original_ad_len\":%u",external ? o->original_adv_len : (unsigned)o->adv_len);
    add(&j,",\"scan_response_data_hex\":"); hex(&j,o->scan_rsp_data,o->scan_rsp_len);
    add(&j,",\"value_hex\":"); hex(&j,o->value,o->value_bytes_len);
    add(&j,",\"value_handle\":%u,\"write_attempted\":%s,\"write_done\":%s,\"write_confirmed\":%s,\"write_without_response\":%s,\"event_tick\":%lu,\"stream_dropped\":%lu,\"indication\":%s,\"security\":",
        o->value_handle, o->write_attempted?"true":"false", o->write_done?"true":"false",
        o->write_confirmed?"true":"false", o->write_without_response?"true":"false",
        (unsigned long)o->event_tick, (unsigned long)o->stream_dropped, o->indication?"true":"false");
    quoted(&j,o->security);
    add(&j,",\"bond_requested\":%s",o->bond_requested?"true":"false");
    add(&j,",\"rssi\":%d,\"connectable\":%s,\"scan_response\":%s,\"address_type\":\"%s\",\"read_attempted\":%s,\"read_ok\":%s,\"unpaired\":%s,\"att_error\":%u,\"error_code\":%u,\"error_source\":",
        o->rssi,o->connectable?"true":"false",o->scan_response?"true":"false",o->random_address?"random":"public",
        o->read_attempted?"true":"false",o->read_ok?"true":"false",o->unpaired?"true":"false",
        o->att_error,o->error_code);
    quoted(&j,o->error_source);
    add(&j,",\"value_len\":%lu,\"truncated\":%s,\"status\":",
        (unsigned long)o->value_len,o->truncated?"true":"false");
    quoted(&j,o->status); add(&j,",\"reason\":"); quoted(&j,o->reason);
    add(&j,",\"confirmed\":false}");
    size_t len=finish(out,cap,&j);
    free(tmp);
    return len;
}
bool sonda_ble_write_report(SondaBleWrite write,void* context,
                            const SondaBleSession* session,const SondaBleObservation* observation) {
    if(!write || !session || !observation) return false;
    size_t cap=1536 + 2*(observation->manufacturer_len + observation->adv_len +
                          observation->scan_rsp_len + observation->value_bytes_len);
    if(cap>4096) return false;
    char* line=malloc(cap);
    if(!line) return false;
    size_t n=sonda_ble_json_session(line,cap,session);
    bool ok=n && write(context,line,n)==n && write(context,"\n",1)==1;
    if(ok) {
        n=sonda_ble_json_observation(line,cap,observation);
        ok=n && write(context,line,n)==n && write(context,"\n",1)==1;
    }
    free(line);
    return ok;
}
