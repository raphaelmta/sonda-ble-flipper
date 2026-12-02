#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SondaBleObserved,
    SondaBleInconclusive,
    SondaBleCandidate,
} SondaBleStatus;

typedef struct {
    bool read_attempted;
    bool read_ok;
    uint8_t att_error;
    bool unpaired;
    size_t value_len;
    bool truncated;
} SondaBleEvidence;

typedef struct {
    bool sensitive_declared;
    bool auth_required;
} SondaBlePolicy;

typedef struct {
    SondaBleStatus status;
    const char* reason;
    bool protected_read;
    bool confirmed;
} SondaBleAssessment;

SondaBleAssessment sonda_ble_assess(const SondaBleEvidence* evidence, const SondaBlePolicy* policy);
