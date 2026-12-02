#include "assessment.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    SondaBleEvidence e={0}; SondaBlePolicy p={0};
    SondaBleAssessment a=sonda_ble_assess(&e,&p);
    assert(a.status==SondaBleObserved && !a.confirmed);
    e.read_attempted=true; e.att_error=0x05;
    a=sonda_ble_assess(&e,&p);
    assert(a.status==SondaBleObserved && a.protected_read && !a.confirmed);
    e.att_error=0; e.read_ok=true; e.value_len=8; e.unpaired=true;
    a=sonda_ble_assess(&e,&p);
    assert(a.status==SondaBleInconclusive && !a.confirmed);
    p.sensitive_declared=true; p.auth_required=true;
    a=sonda_ble_assess(&e,&p);
    assert(a.status==SondaBleCandidate && !a.confirmed);
    e.truncated=true;
    a=sonda_ble_assess(&e,&p);
    assert(a.status==SondaBleInconclusive && !a.confirmed);
    puts("assessment_test ok");
}
