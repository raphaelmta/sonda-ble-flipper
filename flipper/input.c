#include "app_i.h"
#include <stdlib.h>
#include <string.h>

static uint8_t step(uint8_t at, uint8_t count, InputKey key) {
    if(!count) return 0;
    if(at >= count) at = count - 1;
    if(key == InputKeyUp) return at ? at - 1 : count - 1;
    if(key == InputKeyDown) return (at + 1) % count;
    return at;
}

static void clear_write(BleViewModel* m) {
    volatile uint8_t* bytes = m->write_bytes;
    for(size_t i = 0; i < BLE_VIEW_EDIT_MAX; ++i) bytes[i] = 0;
    m->write_len = 0;
    m->write_nibble = 0;
    m->write_handle = 0;
    m->write_without_response = false;
    m->write_notify_mode = 0;
}

static void start_write(BleViewModel* m, uint16_t handle, bool without_response) {
    clear_write(m);
    m->write_handle = handle;
    m->write_without_response = without_response;
    m->write_len = 1;
    m->screen = BleScreenWriteEdit;
}

static void start_notify(BleViewModel* m, uint8_t mode) {
    clear_write(m);
    m->write_handle = m->gatt.cccd;
    m->write_len = 2;
    m->write_bytes[0] = mode;
    m->write_notify_mode = mode;
    m->screen = BleScreenWriteConfirm;
}

static void edit_nibble(BleViewModel* m, InputKey key) {
    uint8_t* byte = &m->write_bytes[m->write_nibble / 2];
    uint8_t shift = (m->write_nibble & 1) ? 0 : 4;
    uint8_t nibble = (*byte >> shift) & 15;
    nibble = key == InputKeyUp ? (nibble + 1) & 15 : (nibble + 15) & 15;
    *byte = (*byte & ~(15 << shift)) | (nibble << shift);
}

static bool confirm_target(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    if(!app->has_selection || !m->peer.connectable ||
       memcmp(m->peer.addr, app->selected_addr, 6) ||
       m->peer.addr_type != app->selected_addr_type) return false;
    // Require the same on-air address and address type at the moment of confirmation.
    BleDevice* current = malloc(sizeof(BleDevice) * BLE_SCAN_MAX_DEVICES);
    if(!current) return false;
    size_t n = ble_scan_snapshot(app->scan, current, BLE_SCAN_MAX_DEVICES, 15000);
    bool present = false;
    for(size_t i = 0; i < n; ++i) {
        if(current[i].addr_type == m->peer.addr_type &&
           !memcmp(current[i].addr, m->peer.addr, 6)) { present = true; break; }
    }
    free(current);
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
    if(m->screen == BleScreenWriteEdit && event->type == InputTypeLong) {
        if(event->key == InputKeyUp && m->write_len < BLE_VIEW_EDIT_MAX) m->write_len++;
        else if(event->key == InputKeyDown && m->write_len > 1) {
            m->write_len--;
            if(m->write_nibble >= m->write_len * 2) m->write_nibble = m->write_len * 2 - 1;
        } else if(event->key == InputKeyOk) m->screen = BleScreenWriteConfirm;
        return true;
    }
    if(event->type == InputTypeLong && event->key == InputKeyOk) {
        if(m->screen == BleScreenDetail) m->screen = BleScreenSaveConfirm;
        else if(m->screen == BleScreenValue) {
            app->save_requested = true;
            m->report_status = 1;
        }
        return true;
    }
    if(event->type == InputTypeLong && event->key == InputKeyRight &&
       m->screen == BleScreenList && app->auto_target.active) {
        app->auto_target.active = false;
        m->auto_profile_active = false;
        app->profile_save_requested = true;
        return true;
    }
    if(event->type != InputTypeShort) return true;
    if(m->screen == BleScreenMode) {
        if(event->key == InputKeyBack) return false;
        if(event->key == InputKeyUp)
            m->scan_mode = m->scan_mode == BleScanPassive ? BleScanMarauderUsb : m->scan_mode - 1;
        else if(event->key == InputKeyDown)
            m->scan_mode = m->scan_mode == BleScanMarauderUsb ? BleScanPassive : m->scan_mode + 1;
        else if(event->key == InputKeyOk) {
            if(m->radio_confirmation_needed && m->scan_mode != BleScanMarauder &&
               m->scan_mode != BleScanMarauderUsb) m->screen = BleScreenRadioConfirm;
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
        else if(event->key == InputKeyOk && m->peer.connectable && !m->peer.external) m->screen = BleScreenConfirm;
        else if(event->key == InputKeyRight && m->peer.connectable && !m->peer.external)
            m->screen = BleScreenAutoConfirm;
        else if(event->key == InputKeyLeft) { m->info_back = BleScreenDetail; m->screen = BleScreenInfo; }
    } else if(m->screen == BleScreenConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenDetail;
        else if(event->key == InputKeyOk && !confirm_target(app)) m->screen = BleScreenDetail;
    } else if(m->screen == BleScreenAutoConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenDetail;
        else if(event->key == InputKeyOk) {
            BleDevice* current = malloc(sizeof(BleDevice) * BLE_SCAN_MAX_DEVICES);
            size_t n = current ? ble_scan_snapshot(app->scan, current, BLE_SCAN_MAX_DEVICES, 15000) : 0;
            bool matched = false;
            for(size_t i = 0; i < n; i++)
                if(current[i].addr_type == m->peer.addr_type &&
                   !memcmp(current[i].addr, m->peer.addr, 6)) { matched = true; break; }
            free(current);
            if(matched && ble_target_profile_set(&app->auto_target, &m->peer)) {
                m->auto_profile_active = true;
                app->profile_save_requested = true;
                m->screen = BleScreenList;
            } else m->screen = BleScreenDetail;
        }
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
            if(app->auto_connect_attempt) {
                app->auto_target.active = false;
                m->auto_profile_active = false;
                app->profile_save_requested = true;
                app->auto_connect_attempt = false;
            }
            ble_gatt_disconnect(app->gatt);
            ble_scanner_scan_resume(app);
            m->screen = BleScreenDetail;
        } else if(event->key == InputKeyLeft && m->gatt.state == BleGattStateReady &&
                  !app->auto_connect_attempt) {
            m->screen = BleScreenPairOptions;
        } else if(event->key == InputKeyRight && m->gatt.state == BleGattStateReady &&
                  m->gatt.services_done) {
            m->screen = BleScreenDumpConfirm;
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
    } else if(m->screen == BleScreenPairOptions) {
        if(event->key == InputKeyBack) m->screen = BleScreenServices;
        else if(event->key == InputKeyUp) m->pair_option = m->pair_option == BlePairJustWorks ?
            BlePairCompareNumber : m->pair_option - 1;
        else if(event->key == InputKeyDown) m->pair_option = m->pair_option == BlePairCompareNumber ?
            BlePairJustWorks : m->pair_option + 1;
        else if(event->key == InputKeyRight) m->pair_bond = !m->pair_bond;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady)
            m->screen = BleScreenPairConfirm;
    } else if(m->screen == BleScreenPairConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenPairOptions;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady) {
            memset(m->pair_code, 0, sizeof(m->pair_code));
            m->pair_digit = 0;
            ble_gatt_pair_begin(app->gatt, m->pair_option, m->pair_bond);
            m->screen = BleScreenPairStatus;
        }
    } else if(m->screen == BleScreenPairStatus) {
        if(m->gatt.pair_enter) {
            if(event->key == InputKeyBack) ble_gatt_pair_cancel(app->gatt);
            else if(event->key == InputKeyLeft && m->pair_digit) m->pair_digit--;
            else if(event->key == InputKeyRight && m->pair_digit < 5) m->pair_digit++;
            else if(event->key == InputKeyUp) m->pair_code[m->pair_digit] =
                (m->pair_code[m->pair_digit] + 1) % 10;
            else if(event->key == InputKeyDown) m->pair_code[m->pair_digit] =
                (m->pair_code[m->pair_digit] + 9) % 10;
            else if(event->key == InputKeyOk) {
                uint32_t code = 0;
                for(size_t i = 0; i < 6; i++) code = code * 10 + m->pair_code[i];
                if(!ble_gatt_pair_passkey(app->gatt, code)) ble_gatt_pair_cancel(app->gatt);
                memset(m->pair_code, 0, sizeof(m->pair_code));
                m->gatt.pair_enter = false;
            }
        } else if(m->gatt.pair_confirm) {
            if(event->key == InputKeyOk || event->key == InputKeyBack) {
                if(!ble_gatt_pair_confirm(app->gatt, event->key == InputKeyOk))
                    ble_gatt_pair_cancel(app->gatt);
                m->gatt.pair_confirm = false;
            }
        } else if(event->key == InputKeyBack) {
            if(m->gatt.pair_state == 1) ble_gatt_pair_cancel(app->gatt);
            else m->screen = BleScreenServices;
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
        if(event->key == InputKeyBack) {
            if(m->gatt.notifying) ble_gatt_set_notify(app->gatt, 0);
            else m->screen = BleScreenChars;
        }
        else if(event->key == InputKeyRight && m->gatt.state == BleGattStateReady)
            m->screen = BleScreenWriteActions;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->char_sel < m->gatt.char_count &&
                (m->gatt.chars[m->char_sel].props & BLE_GATT_PROP_READ) &&
                !(m->gatt.error_source == BleGattErrorAtt &&
                  (m->gatt.error == 0x05 || m->gatt.error == 0x08 || m->gatt.error == 0x0F))) {
            if(m->gatt.truncated && !m->gatt.long_done) ble_gatt_read_long(app->gatt);
            else ble_gatt_read(app->gatt);
            m->report_status = 0;
        }
    } else if(m->screen == BleScreenDumpConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenServices;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->gatt.services_done && m->gatt.service_count) {
            app->dump_stage = 0;
            app->dump_service = app->dump_char = app->dump_count = 0;
            app->dump_started = app->dump_stage_started = furi_get_tick();
            m->dump_active = true;
            m->dump_status = 1;
            m->dump_count = m->dump_service = m->dump_char = 0;
            m->screen = BleScreenDumpProgress;
        }
    } else if(m->screen == BleScreenDumpProgress) {
        if(event->key == InputKeyBack) {
            m->dump_active = false;
            m->dump_status = 3;
            ble_gatt_disconnect(app->gatt);
            ble_scanner_scan_resume(app);
            m->screen = BleScreenDetail;
        }
    } else if(m->screen == BleScreenWriteActions) {
        if(event->key == InputKeyBack) m->screen = BleScreenValue;
        else if(event->key == InputKeyUp || event->key == InputKeyDown)
            m->write_action = step(m->write_action, 6, event->key);
        else if(event->key == InputKeyOk && m->char_sel < m->gatt.char_count &&
                m->gatt.state == BleGattStateReady) {
            const BleGattChar* c = &m->gatt.chars[m->char_sel];
            if(m->write_action == 0 && (c->props & BLE_GATT_PROP_WRITE))
                start_write(m, c->value_handle, false);
            else if(m->write_action == 1 && (c->props & BLE_GATT_PROP_WRITE_NR))
                start_write(m, c->value_handle, true);
            else if(m->write_action == 2 && m->gatt.descs_done && m->gatt.desc_count)
                m->screen = BleScreenWriteDescs;
            else if(m->write_action == 3 && m->gatt.cccd &&
                    (c->props & BLE_GATT_PROP_NOTIFY)) start_notify(m, 1);
            else if(m->write_action == 4 && m->gatt.cccd &&
                    (c->props & BLE_GATT_PROP_INDICATE)) start_notify(m, 2);
            else if(m->write_action == 5 && m->gatt.notifying && m->gatt.cccd) {
                if(ble_gatt_set_notify(app->gatt, 0)) m->screen = BleScreenValue;
            }
        }
    } else if(m->screen == BleScreenWriteDescs) {
        if(event->key == InputKeyBack) m->screen = BleScreenWriteActions;
        else if(event->key == InputKeyUp || event->key == InputKeyDown)
            m->desc_sel = step(m->desc_sel, m->gatt.desc_count, event->key);
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->desc_sel < m->gatt.desc_count)
            start_write(m, m->gatt.descs[m->desc_sel].handle, false);
    } else if(m->screen == BleScreenWriteEdit) {
        if(event->key == InputKeyBack) { clear_write(m); m->screen = BleScreenWriteActions; }
        else if(event->key == InputKeyLeft && m->write_nibble) m->write_nibble--;
        else if(event->key == InputKeyRight && m->write_nibble + 1 < m->write_len * 2)
            m->write_nibble++;
        else if(event->key == InputKeyUp || event->key == InputKeyDown) edit_nibble(m, event->key);
    } else if(m->screen == BleScreenWriteConfirm) {
        if(event->key == InputKeyBack) m->screen = BleScreenWriteEdit;
        else if(event->key == InputKeyOk && m->gatt.state == BleGattStateReady &&
                m->gatt.value_handle && m->write_len && m->write_len <= BLE_VIEW_EDIT_MAX) {
            bool ok = m->write_notify_mode ? ble_gatt_set_notify(app->gatt, m->write_notify_mode) :
                m->write_handle == m->gatt.value_handle ?
                ble_gatt_write(app->gatt, m->write_bytes, m->write_len, m->write_without_response) :
                ble_gatt_write_descriptor(app->gatt, m->write_handle, m->write_bytes, m->write_len);
            if(ok) { clear_write(m); m->screen = BleScreenValue; }
        }
    }
    if(m->screen >= BleScreenServices) ble_gatt_snapshot(app->gatt, &m->gatt);
    return true;
}
