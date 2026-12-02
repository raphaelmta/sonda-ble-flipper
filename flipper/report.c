#include "report.h"
#include <stdarg.h>
#include <stdio.h>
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
        else add(j,"%c",*p);
    }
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
    add(&j,"{\"schema\":1,\"type\":\"session\",\"session_id\":%lu,\"scan_mode\":\"%s\",\"coverage\":\"anuncios_legados\",\"fap_version\":\"0.2\",\"firmware\":\"Momentum d3f89dfe ble_full\",\"duration_ms\":%lu,\"scan_status\":%u,\"received\":%lu,\"processed\":%lu,\"scan_responses\":%lu,\"malformed\":%lu,\"dropped\":%lu,\"ignored\":%lu,\"evicted\":%lu}",
        (unsigned long)s->session_id,s->scan_mode == BleScanActive ? "ativo" : "passivo",(unsigned long)s->duration_ms,s->scan_status,
        (unsigned long)s->metrics.received,(unsigned long)s->metrics.processed,
        (unsigned long)s->metrics.scan_responses,
        (unsigned long)s->metrics.malformed,(unsigned long)s->metrics.dropped,
        (unsigned long)s->metrics.ignored,
        (unsigned long)s->metrics.evicted);
    return finish(out,cap,&j);
}
size_t sonda_ble_json_observation(char* out,size_t cap,const SondaBleObservation* o) {
    if(!out || !o) return 0;
    char tmp[768]; Json j={tmp,sizeof(tmp),0,true};
    add(&j,"{\"schema\":1,\"type\":\"observation\",\"session_id\":%lu,\"device_id\":",(unsigned long)o->session_id);
    quoted(&j,o->device_id); add(&j,",\"source\":"); quoted(&j,o->source);
    add(&j,",\"uuid\":"); quoted(&j,o->uuid);
    add(&j,",\"rssi\":%d,\"connectable\":%s,\"scan_response\":%s,\"address_type\":\"%s\",\"read_attempted\":%s,\"read_ok\":%s,\"unpaired\":%s,\"att_error\":%u,\"value_len\":%lu,\"truncated\":%s,\"status\":",
        o->rssi,o->connectable?"true":"false",o->scan_response?"true":"false",o->random_address?"random":"public",
        o->read_attempted?"true":"false",o->read_ok?"true":"false",o->unpaired?"true":"false",
        o->att_error,(unsigned long)o->value_len,o->truncated?"true":"false");
    quoted(&j,o->status); add(&j,",\"reason\":"); quoted(&j,o->reason);
    add(&j,",\"confirmed\":false}");
    return finish(out,cap,&j);
}
bool sonda_ble_write_report(SondaBleWrite write,void* context,
                            const SondaBleSession* session,const SondaBleObservation* observation) {
    if(!write || !session || !observation) return false;
    char line[768];
    size_t n=sonda_ble_json_session(line,sizeof(line),session);
    if(!n || write(context,line,n)!=n || write(context,"\n",1)!=1) return false;
    n=sonda_ble_json_observation(line,sizeof(line),observation);
    return n && write(context,line,n)==n && write(context,"\n",1)==1;
}
