#include "app_i.h"
#include <string.h>

static uint8_t step(uint8_t at, uint8_t count, InputKey key) {
    if(!count) return 0;
    if(at >= count) at = count - 1;
    if(key == InputKeyUp) return at ? at - 1 : count - 1;
    if(key == InputKeyDown) return (at + 1) % count;
    return at;
}

static bool confirm_target(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    if(!app->has_selection || !m->peer.connectable ||
       memcmp(m->peer.addr, app->selected_addr, 6) ||
       m->peer.addr_type != app->selected_addr_type) return false;
    // Require the same on-air address and address type at the moment of confirmation.
    BleDevice current[BLE_SCAN_MAX_DEVICES];
    size_t n = ble_scan_snapshot(app->scan, current, BLE_SCAN_MAX_DEVICES, 15000);
    bool present = false;
    for(size_t i = 0; i < n; ++i) {
        if(current[i].addr_type == m->peer.addr_type &&
           !memcmp(current[i].addr, m->peer.addr, 6)) { present = true; break; }
    }
    if(!present) return false;
    ble_scan_stop(app->scan);
    m->scanning = false;
    m->service_sel = m->service_scroll = 0;
    if(!ble_gatt_connect(app->gatt, &m->peer)) {
        ble_scanner_scan_resume(app);
        return false;
    }
    m->screen = BleScreenServices;
    return true;
}

bool ble_scanner_handle_input(BleScannerApp* app, const InputEvent* event) {
    BleViewModel* m = &app->model;
    if(event->type == InputTypeLong && event->key == InputKeyOk) {
        if(m->screen == BleScreenDetail) m->screen = BleScreenSaveConfirm;
        else if(m->screen == BleScreenValue) {
            app->save_requested = true;
            m->report_status = 1;
        }
        return true;
    }
    if(event->type != InputTypeShort) return true;
    if(m->screen == BleScreenMode) {
        if(event->key == InputKeyBack) return false;
        if(event->key == InputKeyUp || event->key == InputKeyDown)
            m->scan_mode = m->scan_mode == BleScanPassive ? BleScanActive : BleScanPassive;
        else if(event->key == InputKeyOk) {
            if(m->radio_confirmation_needed) m->screen = BleScreenRadioConfirm;
            else {
                ble_scanner_scan_resume(app);
                m->screen = BleScreenList;
            }
        }
    } else if(m->screen == BleScreenRadioConfirm) {
        if(event->key == InputKeyBack) return false;
        if(event->key == InputKeyOk) {
            ble_scanner_scan_resume(app);
            m->screen = BleScreenList;
        }
    } else if(m->screen == BleScreenList) {
        if(event->key == InputKeyBack) return false;
        if(event->key == InputKeyOk && !m->count && !m->scanning) {
            ble_scanner_scan_resume(app);
        }
        if(event->key == InputKeyOk && m->count) {
            ble_scanner_select(app, m->selected);
            m->peer = m->devices[m->selected];
            memset(&m->gatt, 0, sizeof(m->gatt));
            m->report_status = 0;
            m->detail_page = 0;
            m->screen = BleScreenDetail;
        } else if(m->count && (event->key == InputKeyUp || event->key == InputKeyDown)) {
            ble_scanner_select(app, step(m->selected, m->count, event->key));
        } else if(event->key == InputKeyLeft) {
            m->info_back = BleScreenList;
            m->screen = BleScreenInfo;
        }
    } else if(m->screen == BleScreenDetail) {
        if(event->key == InputKeyBack) m->screen = BleScreenList;
        else if(event->key == InputKeyUp) m->detail_page = (m->detail_page + 2) % 3;
        else if(event->key == InputKeyDown) m->detail_page = (m->detail_page + 1) % 3;
        else if(event->key == InputKeyOk && m->peer.connectable) m->screen = BleScreenConfirm;
        else if(event->key == InputKeyLeft) { m->info_back = BleScreenDetail; m->screen = BleScreenInfo; }
    } else if(m->screen == BleScreenConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenDetail;
        else if(event->key == InputKeyOk && !confirm_target(app)) m->screen = BleScreenDetail;
    } else if(m->screen == BleScreenSaveConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenDetail;
        else if(event->key == InputKeyOk) {
            app->save_requested = true;
            m->report_status = 1;
            m->screen = BleScreenDetail;
        }
    } else if(m->screen == BleScreenInfo) {
        if(event->key == InputKeyUp) m->info_page = (m->info_page + BLE_INFO_PAGES - 1) % BLE_INFO_PAGES;
        else if(event->key == InputKeyDown) m->info_page = (m->info_page + 1) % BLE_INFO_PAGES;
        else m->screen = m->info_back;
    } else if(m->screen == BleScreenServices) {
        if(event->key == InputKeyBack) {
            ble_gatt_disconnect(app->gatt);
            ble_scanner_scan_resume(app);
            m->screen = BleScreenDetail;
        } else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady) {
            if(m->gatt.service_count && m->service_sel < m->gatt.service_count) {
                m->char_sel = m->char_scroll = 0;
                ble_gatt_discover_chars(app->gatt, m->service_sel);
                m->screen = BleScreenChars;
            }
        } else if(event->key == InputKeyUp || event->key == InputKeyDown) {
            m->service_sel = step(m->service_sel, m->gatt.service_count, event->key);
            ble_view_scroll(m->service_sel, &m->service_scroll);
        }
    } else if(m->screen == BleScreenChars) {
        if(event->key == InputKeyBack) m->screen = BleScreenServices;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->char_sel < m->gatt.char_count) {
            ble_gatt_select(app->gatt, m->char_sel);
            if(m->gatt.chars[m->char_sel].props & BLE_GATT_PROP_READ) ble_gatt_read(app->gatt);
            m->report_status = 0;
            m->screen = BleScreenValue;
        } else if(event->key == InputKeyUp || event->key == InputKeyDown) {
            m->char_sel = step(m->char_sel, m->gatt.char_count, event->key);
            ble_view_scroll(m->char_sel, &m->char_scroll);
        }
    } else if(m->screen == BleScreenValue) {
        if(event->key == InputKeyBack) m->screen = BleScreenChars;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->char_sel < m->gatt.char_count &&
                (m->gatt.chars[m->char_sel].props & BLE_GATT_PROP_READ) &&
                m->gatt.error != 0x05 && m->gatt.error != 0x08 && m->gatt.error != 0x0F) {
            if(m->gatt.truncated && !m->gatt.long_done) ble_gatt_read_long(app->gatt);
            else ble_gatt_read(app->gatt);
            m->report_status = 0;
        }
    }
    if(m->screen >= BleScreenServices) ble_gatt_snapshot(app->gatt, &m->gatt);
    return true;
}
