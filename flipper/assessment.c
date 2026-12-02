#include "assessment.h"

SondaBleAssessment sonda_ble_assess(const SondaBleEvidence* e, const SondaBlePolicy* p) {
    SondaBleAssessment a={.status=SondaBleObserved,.reason="No read attempted; inventory only",.confirmed=false};
    if(!e) return a;
    if(e->att_error==0x05 || e->att_error==0x08 || e->att_error==0x0F) {
        a.reason="ATT authentication or authorization barrier observed";
        a.protected_read=true;
        return a;
    }
    if(!e->read_attempted) return a;
    if(e->att_error) {
        a.status=SondaBleInconclusive;
        a.reason="Read failed with ATT error";
        return a;
    }
    if(!e->read_ok) {
        a.status=SondaBleInconclusive;
        a.reason="No completed read response";
        return a;
    }
    if(e->truncated) {
        a.status=SondaBleInconclusive;
        a.reason="Value incomplete; cannot assess content";
        return a;
    }
    if(!e->value_len) {
        a.status=SondaBleInconclusive;
        a.reason="Empty value; no exposure shown";
        return a;
    }
    if(!p || !p->sensitive_declared || !p->auth_required) {
        a.status=SondaBleInconclusive;
        a.reason="Readable value; owner policy and sensitivity not established";
        return a;
    }
    if(!e->unpaired) {
        a.status=SondaBleInconclusive;
        a.reason="Read was not verified as unauthenticated";
        return a;
    }
    a.status=SondaBleCandidate;
    a.reason="Owner expected authentication for sensitive value, but unpaired read succeeded";
    return a;
}
