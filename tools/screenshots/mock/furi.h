#pragma once

// host stand-in for the bits of furi the view code uses

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#define COUNT_OF(x) (sizeof(x) / sizeof(x[0]))
#define UNUSED(x)   (void)(x)

// handles the app struct holds, never touched by the view or input code on host
typedef struct FuriMutex FuriMutex;
typedef struct FuriMessageQueue FuriMessageQueue;
typedef struct FuriString FuriString;
typedef struct FuriStreamBuffer FuriStreamBuffer;
typedef enum { FuriMutexTypeNormal } FuriMutexType;

// the event test compiles gatt_event.c, which takes the gatt lock per event
typedef enum {
    FuriStatusOk,
} FuriStatus;

#define FuriWaitForever 0xFFFFFFFFu
#define furi_check(x)   ((void)(x))

// provided by the test harness
FuriStatus furi_mutex_acquire(FuriMutex* mutex, uint32_t timeout);
void furi_mutex_release(FuriMutex* mutex);
FuriMutex* furi_mutex_alloc(FuriMutexType type);
void furi_mutex_free(FuriMutex* mutex);
void furi_delay_ms(uint32_t milliseconds);
uint32_t furi_get_tick(void);
uint32_t furi_ms_to_ticks(uint32_t milliseconds);
FuriStreamBuffer* furi_stream_buffer_alloc(size_t size, size_t trigger);
void furi_stream_buffer_free(FuriStreamBuffer* buffer);
size_t furi_stream_buffer_send(FuriStreamBuffer* buffer, const void* data, size_t len, uint32_t wait);
size_t furi_stream_buffer_receive(FuriStreamBuffer* buffer, void* data, size_t len, uint32_t wait);
