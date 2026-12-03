#pragma once

#include "scan.h"
#include "gatt.h"
#include <gui/canvas.h>

#define BLE_VIEW_ROWS    5
#define BLE_VIEW_ROW_H   10
#define BLE_VIEW_LIST_Y0 19
#define BLE_VIEW_EDIT_MAX BLE_GATT_WRITE_MAX

typedef enum {
    BleScreenMode,
    BleScreenList,
    BleScreenDetail,
    BleScreenInfo,
    BleScreenConfirm,
    BleScreenSaveConfirm,
    BleScreenRadioConfirm,
    BleScreenAutoConfirm,
    BleScreenDumpConfirm,
    BleScreenServices,
    BleScreenChars,
    BleScreenValue,
    BleScreenWriteActions,
    BleScreenWriteDescs,
    BleScreenWriteEdit,
    BleScreenWriteConfirm,
    BleScreenDumpProgress,
    BleScreenPairOptions,
    BleScreenPairConfirm,
    BleScreenPairStatus,
} BleScreen;

typedef struct {
    BleDevice devices[BLE_SCAN_MAX_DEVICES];
    uint8_t count;
    uint8_t selected;
    uint8_t scroll;
    BleScreen screen;
    // 0 = summary, 1 = raw vendor data
    uint8_t detail_page;
    bool supported;
    bool scanning;
    BleScanMode scan_mode;
    bool radio_confirmation_needed;
    uint8_t scan_status;
    uint32_t reports;
    BleScanMetrics metrics;
    uint8_t report_status; // 0 none, 1 writing, 2 saved, 3 SD/write error
    // device shown in details and connected to. a copy, so it can't turn into another one
    BleDevice peer;
    // gatt session, snapshot refreshed by the main loop
    BleGattInfo gatt;
    uint8_t service_sel;
    uint8_t service_scroll;
    uint8_t char_sel;
    uint8_t char_scroll;
    uint8_t write_action;
    uint8_t desc_sel;
    uint8_t write_len;
    uint8_t write_bytes[BLE_VIEW_EDIT_MAX];
    uint8_t write_nibble;
    uint16_t write_handle;
    bool write_without_response;
    uint8_t write_notify_mode;
    bool auto_profile_active;
    BlePairMode pair_option;
    bool pair_bond;
    uint8_t pair_digit;
    uint8_t pair_code[6];
    uint8_t auto_profile_failures;
    bool dump_active;
    uint8_t dump_count;
    uint8_t dump_service;
    uint8_t dump_char;
    uint8_t dump_status; // 0 none, 1 running, 2 done, 3 failed/cancelled
    uint8_t info_page;
    // screen Left came from, Back on the info pages returns to it
    BleScreen info_back;
} BleViewModel;

void ble_view_draw(Canvas* canvas, const BleViewModel* model);

/** scrolls a BLE_VIEW_ROWS window just far enough to show sel */
static inline void ble_view_scroll(uint8_t sel, uint8_t* scroll) {
    if(sel < *scroll) *scroll = sel;
    if(sel >= *scroll + BLE_VIEW_ROWS) *scroll = sel - BLE_VIEW_ROWS + 1;
}

/** top line with a rule below, right may be NULL */
void ble_view_header(Canvas* canvas, const char* left, const char* right);
/** list row, inverted when selected. mid ends at x 88, right at 126, both may be NULL */
void ble_view_row(
    Canvas* canvas,
    size_t row,
    bool selected,
    const char* left,
    const char* mid,
    const char* right);

/** "AA:BB:CC:DD:EE:FF", buf >= 18 */
void ble_view_format_addr(char* buf, const uint8_t* addr);

/** help pages (view_info.c) */
#define BLE_INFO_PAGES 7
void ble_view_draw_info(Canvas* canvas, const BleViewModel* model);

/** services, characteristics and value screens (view_gatt.c) */
void ble_view_draw_gatt(Canvas* canvas, const BleViewModel* model);
