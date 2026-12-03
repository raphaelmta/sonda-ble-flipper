#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct FuriHalSerialHandle FuriHalSerialHandle;
typedef enum { FuriHalSerialRxEventData = 1 } FuriHalSerialRxEvent;
FuriHalSerialHandle* furi_hal_serial_control_acquire(int id);
void furi_hal_serial_control_release(FuriHalSerialHandle* handle);
void furi_hal_serial_init(FuriHalSerialHandle* handle, uint32_t baud);
void furi_hal_serial_deinit(FuriHalSerialHandle* handle);
void furi_hal_serial_async_rx_start(FuriHalSerialHandle* handle, void (*callback)(FuriHalSerialHandle*, FuriHalSerialRxEvent, void*), void* context, bool dma);
void furi_hal_serial_async_rx_stop(FuriHalSerialHandle* handle);
uint8_t furi_hal_serial_async_rx(FuriHalSerialHandle* handle);
void furi_hal_serial_tx(FuriHalSerialHandle* handle, const uint8_t* data, size_t size);
void furi_hal_serial_tx_wait_complete(FuriHalSerialHandle* handle);
