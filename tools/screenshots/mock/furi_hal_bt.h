#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { FuriHalBtStackUnknown, FuriHalBtStackFull, FuriHalBtStackFullExtended } FuriHalBtStack;
bool furi_hal_bt_is_alive(void);
FuriHalBtStack furi_hal_bt_get_radio_stack(void);
bool furi_hal_bt_is_active(void);
void furi_hal_bt_stop_advertising(void);
void furi_hal_bt_start_advertising(void);
uint8_t furi_hal_bt_start_scan(uint16_t interval, uint16_t window, bool active);
void furi_hal_bt_stop_scan(void);
uint8_t furi_hal_bt_pairing_configure(uint8_t io_capability, bool mitm, bool bonding);
void furi_hal_bt_pairing_restore(void);
uint8_t furi_hal_bt_hci_command(uint16_t opcode, const void* params, uint8_t params_len, void* resp, uint8_t resp_len);
