#include "app_i.h"
#include "assessment.h"
#include "report.h"
#include "uuid.h"
#include <furi.h>
#include <furi_hal_random.h>
#include <furi_hal_bt.h>
#include <string.h>
#include <stdio.h>

#define REFRESH_MS 250
#define DEVICE_MAX_AGE 60000
#define TARGET_PROFILE_PATH APP_DATA_PATH("auto-target.bin")
#define DUMP_ITEM_TIMEOUT_MS 10000
#define DUMP_TOTAL_TIMEOUT_MS 1200000
#define DUMP_MAX_OBSERVATIONS 128

enum { DumpWaitServices, DumpWaitChars, DumpSelectChar, DumpWaitRead, DumpWaitSave };

static uint8_t profile_checksum(const uint8_t* bytes, size_t n) {
    uint8_t crc = 0xA7;
    for(size_t i = 0; i < n; i++) crc = (uint8_t)((crc << 1) | (crc >> 7)) ^ bytes[i];
    return crc;
}

bool ble_scanner_profile_save(BleScannerApp* app) {
    uint8_t data[13] = {'S','B','P','1', app->auto_target.addr_type};
    memcpy(&data[5], app->auto_target.addr, 6);
    data[11] = app->auto_target.active ? 1 : 0;
    data[12] = profile_checksum(data, 12);
    File* file = storage_file_alloc(app->storage);
    bool opened = storage_file_open(file, TARGET_PROFILE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    bool ok = opened && storage_file_write(file, data, sizeof(data)) == sizeof(data);
    if(opened) storage_file_close(file);
    storage_file_free(file);
    return ok;
}

static void profile_load(BleScannerApp* app) {
    uint8_t data[13];
    File* file = storage_file_alloc(app->storage);
    bool opened = storage_file_open(file, TARGET_PROFILE_PATH, FSAM_READ, FSOM_OPEN_EXISTING);
    bool ok = opened && storage_file_read(file, data, sizeof(data)) == sizeof(data);
    if(opened) storage_file_close(file);
    storage_file_free(file);
    if(!ok || memcmp(data, "SBP1", 4) || data[12] != profile_checksum(data, 12) || data[11] > 1)
        return;
    BleDevice selected = {.connectable = true, .addr_type = data[4]};
    memcpy(selected.addr, &data[5], 6);
    if(ble_target_profile_set(&app->auto_target, &selected)) {
        app->auto_target.active = data[11] != 0;
        app->model.auto_profile_active = app->auto_target.active;
    }
}

static void draw_callback(Canvas* canvas, void* context) {
    BleScannerApp* app = context;
    furi_check(furi_mutex_acquire(app->model_mutex, FuriWaitForever) == FuriStatusOk);
    ble_view_draw(canvas, &app->model);
    furi_mutex_release(app->model_mutex);
}

static void input_callback(InputEvent* event, void* context) {
    BleScannerApp* app = context;
    furi_message_queue_put(app->input_queue, event, FuriWaitForever);
}

void ble_scanner_select(BleScannerApp* app, uint8_t index) {
    BleViewModel* m = &app->model;
    if(index >= m->count) return;
    m->selected = index;
    ble_view_scroll(index, &m->scroll);
    memcpy(app->selected_addr, m->devices[index].addr, 6);
    app->selected_addr_type = m->devices[index].addr_type;
    app->selected_sid = m->devices[index].sid;
    app->has_selection = true;
}

void ble_scanner_scan_resume(BleScannerApp* app) {
    app->model.scan_status = ble_scan_start(app->scan, app->model.scan_mode);
    app->model.scanning = app->model.scan_status == 0;
    if(!app->model.scanning) app->scan_retry_tick = furi_get_tick() + furi_ms_to_ticks(1000);
}

static void refresh_scan(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    m->count = ble_scan_snapshot(app->scan, m->devices, BLE_SCAN_MAX_DEVICES, DEVICE_MAX_AGE);
    if(m->scan_mode == BleScanMarauder && !ble_scan_running(app->scan)) {
        m->scanning = false;
        m->scan_status = 0xFD;
    }
    m->reports = ble_scan_report_count(app->scan);
    ble_scan_get_metrics(app->scan, &m->metrics);
    if(!m->count) {
        m->selected = m->scroll = 0;
        return;
    }
    if(!app->has_selection) ble_scanner_select(app, 0);
    uint8_t index = m->selected < m->count ? m->selected : m->count - 1;
    for(uint8_t i = 0; i < m->count; i++) {
        if(m->devices[i].addr_type == app->selected_addr_type &&
           m->devices[i].sid == app->selected_sid &&
           !memcmp(m->devices[i].addr, app->selected_addr, 6)) {
            index = i;
            if(m->screen == BleScreenDetail) m->peer = m->devices[i];
            break;
        }
    }
    m->selected = index;
    ble_view_scroll(index, &m->scroll);
    if(m->screen == BleScreenList && app->auto_target.active && m->scanning &&
       m->scan_mode != BleScanMarauder && m->scan_mode != BleScanMarauderUsb) {
        uint32_t now = furi_get_tick();
        for(size_t i = 0; i < m->count; i++) {
            if(!ble_target_profile_matches(&app->auto_target, &m->devices[i], now,
                                           furi_ms_to_ticks(15000))) continue;
            m->peer = m->devices[i];
            m->service_sel = m->service_scroll = 0;
            memset(&m->gatt, 0, sizeof(m->gatt));
            ble_scan_stop(app->scan);
            m->scanning = false;
            if(ble_gatt_connect(app->gatt, &m->peer)) {
                app->auto_connect_attempt = true;
                m->screen = BleScreenServices;
            } else {
                ble_target_profile_failed(&app->auto_target, now, furi_ms_to_ticks(1000));
                m->auto_profile_active = app->auto_target.active;
                m->auto_profile_failures = app->auto_target.failures;
                app->profile_save_requested = true;
                ble_scanner_scan_resume(app);
            }
            break;
        }
    }
}

static void refresh_gatt(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    ble_gatt_snapshot(app->gatt, &m->gatt);
    if(app->auto_connect_attempt && m->gatt.state == BleGattStateFailed) {
        app->auto_connect_attempt = false;
        ble_target_profile_failed(&app->auto_target, furi_get_tick(), furi_ms_to_ticks(1000));
        m->auto_profile_active = app->auto_target.active;
        m->auto_profile_failures = app->auto_target.failures;
        app->profile_save_requested = true;
        ble_scanner_scan_resume(app);
        m->screen = BleScreenList;
        return;
    }
    if(m->gatt.pair_state == 1) return;
    if(m->gatt.state == BleGattStateReady && !m->gatt.services_done) {
        ble_gatt_discover_services(app->gatt);
    } else if(m->screen >= BleScreenValue && m->screen <= BleScreenWriteConfirm &&
              m->gatt.state == BleGattStateReady &&
              m->gatt.value_handle && !m->gatt.descs_done) {
        ble_gatt_discover_descs(app->gatt);
    }
}

static void dump_abort(BleScannerApp* app) {
    app->model.dump_active = false;
    app->model.dump_status = 3;
    ble_gatt_disconnect(app->gatt);
    ble_scanner_scan_resume(app);
    app->model.screen = BleScreenDetail;
}

static void dump_tick(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    if(!m->dump_active || m->screen != BleScreenDumpProgress) return;
    uint32_t now = furi_get_tick();
    if(m->gatt.state == BleGattStateFailed || m->gatt.state == BleGattStateIdle ||
       now - app->dump_started > furi_ms_to_ticks(DUMP_TOTAL_TIMEOUT_MS) ||
       (m->gatt.state == BleGattStateBusy &&
        now - app->dump_stage_started > furi_ms_to_ticks(DUMP_ITEM_TIMEOUT_MS))) {
        dump_abort(app);
        return;
    }
    if(app->dump_stage == DumpWaitServices) {
        if(m->gatt.state != BleGattStateReady || !m->gatt.services_done) return;
        if(!m->gatt.service_count || !ble_gatt_discover_chars(app->gatt, 0)) {
            dump_abort(app);
            return;
        }
        app->dump_stage = DumpWaitChars;
        app->dump_stage_started = now;
    } else if(app->dump_stage == DumpWaitChars) {
        if(m->gatt.state == BleGattStateReady) app->dump_stage = DumpSelectChar;
    } else if(app->dump_stage == DumpSelectChar) {
        if(m->gatt.state != BleGattStateReady) return;
        if(app->dump_char >= m->gatt.char_count) {
            app->dump_service++;
            app->dump_char = 0;
            if(app->dump_service >= m->gatt.service_count ||
               app->dump_count >= DUMP_MAX_OBSERVATIONS) {
                m->dump_active = false;
                m->dump_status = 2;
                m->screen = BleScreenServices;
                return;
            }
            if(!ble_gatt_discover_chars(app->gatt, app->dump_service)) {
                dump_abort(app);
                return;
            }
            app->dump_stage = DumpWaitChars;
            app->dump_stage_started = now;
            return;
        }
        m->service_sel = app->dump_service;
        m->char_sel = app->dump_char;
        m->dump_service = app->dump_service;
        m->dump_char = app->dump_char;
        if(!(m->gatt.chars[app->dump_char].props & BLE_GATT_PROP_READ)) {
            app->dump_char++;
            return;
        }
        ble_gatt_select(app->gatt, app->dump_char);
        ble_gatt_read(app->gatt); // an immediate HCI error is still recorded as an item
        app->dump_stage = DumpWaitRead;
        app->dump_stage_started = now;
    } else if(app->dump_stage == DumpWaitRead) {
        if(m->gatt.state != BleGattStateReady) return;
        if(!m->gatt.error && m->gatt.truncated && !m->gatt.long_done &&
           m->gatt.value_len < BLE_GATT_VALUE_LEN && ble_gatt_read_long(app->gatt)) {
            app->dump_stage_started = now;
            return;
        }
        m->report_status = 1;
        app->save_requested = true;
        app->dump_stage = DumpWaitSave;
    } else if(app->dump_stage == DumpWaitSave) {
        if(m->report_status == 1) return;
        if(m->report_status != 2) { dump_abort(app); return; }
        app->dump_count++;
        m->dump_count = app->dump_count;
        m->report_status = 0;
        app->dump_char++;
        app->dump_stage = DumpSelectChar;
    }
}

static size_t file_write(void* context, const char* bytes, size_t len) {
    return storage_file_write((File*)context, bytes, len);
}

static bool save_report(BleScannerApp* app) {
    SondaBleSession session = {0};
    SondaBleObservation obs = {0};
    char uuid[40] = "";
    furi_check(furi_mutex_acquire(app->model_mutex, FuriWaitForever) == FuriStatusOk);
    BleViewModel* m = &app->model;
    // Keep the on-screen selection and GATT bytes stable while SD writes run.
    BleDevice peer = m->peer;
    BleGattInfo* gatt = malloc(sizeof(BleGattInfo));
    if(!gatt) {
        app->model.report_status = 3;
        furi_mutex_release(app->model_mutex);
        return false;
    }
    *gatt = m->gatt;
    uint8_t char_sel = m->char_sel;
    session.session_id = app->session_id;
    session.scan_mode = m->scan_mode;
    uint32_t ticks = furi_get_tick() - app->start_tick;
    session.duration_ms = (uint32_t)(((uint64_t)ticks * 1000u) / furi_ms_to_ticks(1000));
    session.scan_status = m->scan_status;
    ble_scan_get_metrics(app->scan, &session.metrics);
    obs.session_id = session.session_id;
    obs.device_id = "selected-1";
    obs.collector = peer.external ? "marauder-c5" : "flipper";
    obs.legacy_advertising = peer.legacy;
    obs.sid = peer.sid;
    obs.primary_phy = peer.primary_phy;
    obs.secondary_phy = peer.secondary_phy;
    obs.tx_power = peer.tx_power;
    obs.data_status = peer.data_status;
    obs.original_adv_len = peer.original_adv_len;
    bool streaming = gatt->stream_count > 0;
    const BleGattStreamEvent* last = streaming ?
        &gatt->stream[(gatt->stream_head + BLE_GATT_STREAM_MAX - 1) % BLE_GATT_STREAM_MAX] : NULL;
    bool writing = !streaming && (gatt->write_pending || gatt->write_done);
    obs.source = streaming ? (last->indication ? "indication" : "notification") :
                 writing ? (gatt->write_handle == gatt->value_handle ? "gatt_write" : "descriptor_write") :
                 gatt->read_attempted ? "gatt_read" : "advertisement";
    obs.rssi = peer.rssi;
    obs.connectable = peer.connectable;
    obs.scan_response = peer.scan_rsp;
    obs.random_address = peer.addr_type != 0;
    obs.read_attempted = !streaming && !writing && gatt->read_attempted;
    obs.read_ok = !streaming && !writing && gatt->read_ok;
    obs.unpaired = streaming ? !last->encrypted : writing ? !gatt->write_encrypted :
                   gatt->read_attempted ? !gatt->read_encrypted : !gatt->pair_encrypted;
    obs.att_error = gatt->error_source == BleGattErrorAtt ? gatt->error : 0;
    obs.error_code = gatt->error;
    static const char* const error_sources[] = {"none", "att", "stack", "hci", "app"};
    obs.error_source = gatt->error_source < COUNT_OF(error_sources) ?
        error_sources[gatt->error_source] : "unknown";
    obs.value_len = streaming ? last->original_len : writing ? gatt->write_len : gatt->value_len;
    obs.truncated = streaming ? last->original_len > last->len :
                    !writing && (gatt->truncated || gatt->value_overflow ||
                                 (peer.external && peer.data_status != 0));
    memcpy(obs.address, peer.addr, sizeof(obs.address));
    obs.address_type = peer.addr_type;
    obs.name = gatt->peer_name_set ? gatt->peer_name : peer.name;
    obs.name_source = gatt->peer_name_set ? "gatt" : "advertisement";
    obs.manufacturer_present = peer.company != BLE_SCAN_NO_COMPANY;
    obs.manufacturer_id = peer.company;
    obs.manufacturer_data = peer.mf;
    obs.manufacturer_len = peer.mf_len;
    obs.manufacturer_truncated = peer.mf_truncated;
    obs.adv_data = peer.adv_data;
    obs.adv_len = peer.adv_data_len;
    obs.scan_rsp_data = peer.scan_rsp_data;
    obs.scan_rsp_len = peer.scan_rsp_data_len;
    obs.value = streaming ? last->value : writing ? gatt->write_value : gatt->read_ok ? gatt->value : NULL;
    obs.value_bytes_len = streaming ? last->len : writing ? gatt->write_len : gatt->read_ok ? gatt->value_len : 0;
    obs.value_handle = streaming ? last->handle : writing ? gatt->write_handle : gatt->value_handle;
    obs.write_attempted = writing;
    obs.write_done = writing && gatt->write_done;
    obs.write_confirmed = writing && gatt->write_confirmed;
    obs.write_without_response = writing && gatt->write_without_response;
    obs.event_tick = streaming ? last->tick : 0;
    obs.stream_dropped = gatt->stream_dropped;
    obs.indication = streaming && last->indication;
    obs.security = obs.unpaired ? "unpaired" : "encrypted";
    obs.bond_requested = gatt->pair_state == 2 && gatt->pair_bond_requested;
    if((gatt->read_attempted || writing || streaming) && char_sel < gatt->char_count)
        ble_uuid_format(uuid, sizeof(uuid), gatt->chars[char_sel].uuid, gatt->chars[char_sel].uuid_len);
    else if(peer.uuid_count) snprintf(uuid, sizeof(uuid), "%04X", peer.uuids[0]);
    obs.uuid = uuid;
    SondaBleEvidence evidence = {.read_attempted=obs.read_attempted,.read_ok=obs.read_ok,
        .att_error=obs.att_error,.unpaired=obs.unpaired,.value_len=obs.value_len,
        .truncated=obs.truncated};
    SondaBleAssessment assessment = sonda_ble_assess(&evidence, NULL);
    obs.status = (writing || streaming || assessment.status == SondaBleObserved) ?
                 "observacao" : "inconclusivo";
    obs.reason = streaming ? "GATT stream event captured" :
                 writing ? "GATT write result recorded; effect on target not inferred" : assessment.reason;
    furi_mutex_release(app->model_mutex);

    char path[80];
    snprintf(path, sizeof(path), APP_DATA_PATH("report-%08lX-%02lu.jsonl"),
             (unsigned long)app->session_id, (unsigned long)++app->save_index);
    File* file = storage_file_alloc(app->storage);
    bool opened = storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    bool saved = opened && sonda_ble_write_report(file_write, file, &session, &obs);
    if(opened) storage_file_close(file);
    storage_file_free(file);
    if(opened && !saved) storage_common_remove(app->storage, path);
    volatile uint8_t* secret = (volatile uint8_t*)gatt;
    for(size_t i = 0; i < sizeof(*gatt); i++) secret[i] = 0;
    free(gatt);
    furi_check(furi_mutex_acquire(app->model_mutex, FuriWaitForever) == FuriStatusOk);
    app->model.report_status = saved ? 2 : 3;
    furi_mutex_release(app->model_mutex);
    return saved;
}

int32_t ble_scanner_main(void* p) {
    UNUSED(p);
    BleScannerApp* app = malloc(sizeof(BleScannerApp));
    memset(app, 0, sizeof(*app));
    app->model_mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    app->input_queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    app->scan = ble_scan_alloc();
    app->storage = furi_record_open(RECORD_STORAGE);
    profile_load(app);
    app->start_tick = furi_get_tick();
    app->session_id = furi_hal_random_get();
    app->model.supported = true; // the Marauder mode also works with a light internal radio stack
    app->model.screen = BleScreenMode;
    app->model.scan_mode = BleScanPassive;
    app->model.radio_confirmation_needed = furi_hal_bt_is_active();
    if(app->model.supported) app->gatt = ble_gatt_alloc();
    app->view_port = view_port_alloc();
    view_port_draw_callback_set(app->view_port, draw_callback, app);
    view_port_input_callback_set(app->view_port, input_callback, app);
    app->gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(app->gui, app->view_port, GuiLayerFullscreen);

    InputEvent event;
    bool running = true;
    while(running) {
        bool got_input = furi_message_queue_get(app->input_queue, &event, REFRESH_MS) == FuriStatusOk;
        furi_check(furi_mutex_acquire(app->model_mutex, FuriWaitForever) == FuriStatusOk);
        BleViewModel* m = &app->model;
        if(got_input) {
            running = m->supported ? ble_scanner_handle_input(app, &event) : event.key != InputKeyBack;
        } else {
            if(app->gatt) ble_gatt_tick(app->gatt);
            if(m->screen >= BleScreenServices && app->gatt) refresh_gatt(app);
            else if(m->scanning) refresh_scan(app);
            else if(m->screen == BleScreenList &&
                    (app->auto_target.active || m->scan_status == 0x82) &&
                    (int32_t)(furi_get_tick() - app->scan_retry_tick) >= 0)
                ble_scanner_scan_resume(app);
            if(m->screen == BleScreenDumpProgress) dump_tick(app);
        }
        furi_mutex_release(app->model_mutex);
        if(app->save_requested) {
            app->save_requested = false;
            save_report(app);
        }
        if(app->profile_save_requested) {
            app->profile_save_requested = false;
            if(!ble_scanner_profile_save(app)) {
                furi_check(furi_mutex_acquire(app->model_mutex, FuriWaitForever) == FuriStatusOk);
                app->auto_target.active = false;
                app->model.auto_profile_active = false;
                app->model.report_status = 3;
                furi_mutex_release(app->model_mutex);
            }
        }
        view_port_update(app->view_port);
    }

    if(app->gatt) ble_gatt_free(app->gatt);
    ble_scan_free(app->scan);
    gui_remove_view_port(app->gui, app->view_port);
    view_port_free(app->view_port);
    furi_record_close(RECORD_GUI);
    furi_record_close(RECORD_STORAGE);
    furi_message_queue_free(app->input_queue);
    furi_mutex_free(app->model_mutex);
    volatile uint8_t* secret = (volatile uint8_t*)&app->model;
    for(size_t i=0; i<sizeof(app->model); i++) secret[i]=0;
    free(app);
    return 0;
}
