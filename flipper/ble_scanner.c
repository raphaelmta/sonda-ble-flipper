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
    app->has_selection = true;
}

void ble_scanner_scan_resume(BleScannerApp* app) {
    app->model.scan_status = ble_scan_start(app->scan, app->model.scan_mode);
    app->model.scanning = app->model.scan_status == 0;
}

static void refresh_scan(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    m->count = ble_scan_snapshot(app->scan, m->devices, BLE_SCAN_MAX_DEVICES, DEVICE_MAX_AGE);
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
           !memcmp(m->devices[i].addr, app->selected_addr, 6)) {
            index = i;
            if(m->screen == BleScreenDetail) m->peer = m->devices[i];
            break;
        }
    }
    m->selected = index;
    ble_view_scroll(index, &m->scroll);
}

static void refresh_gatt(BleScannerApp* app) {
    BleViewModel* m = &app->model;
    ble_gatt_snapshot(app->gatt, &m->gatt);
    if(m->gatt.state == BleGattStateReady && !m->gatt.services_done) {
        ble_gatt_discover_services(app->gatt);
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
    session.session_id = app->session_id;
    session.scan_mode = m->scan_mode;
    uint32_t ticks = furi_get_tick() - app->start_tick;
    session.duration_ms = (uint32_t)(((uint64_t)ticks * 1000u) / furi_ms_to_ticks(1000));
    session.scan_status = m->scan_status;
    ble_scan_get_metrics(app->scan, &session.metrics);
    obs.session_id = session.session_id;
    obs.device_id = "selected-1";
    obs.source = m->gatt.read_attempted ? "gatt_read" : "advertisement";
    obs.rssi = m->peer.rssi;
    obs.connectable = m->peer.connectable;
    obs.scan_response = m->peer.scan_rsp;
    obs.random_address = m->peer.addr_type != 0;
    obs.read_attempted = m->gatt.read_attempted;
    obs.read_ok = m->gatt.read_ok;
    obs.unpaired = true; // this FAP has no pairing path
    obs.att_error = m->gatt.error;
    obs.value_len = m->gatt.value_len;
    obs.truncated = m->gatt.truncated || m->gatt.value_overflow;
    if(m->gatt.read_attempted && m->char_sel < m->gatt.char_count)
        ble_uuid_format(uuid, sizeof(uuid), m->gatt.chars[m->char_sel].uuid, m->gatt.chars[m->char_sel].uuid_len);
    else if(m->peer.uuid_count) snprintf(uuid, sizeof(uuid), "%04X", m->peer.uuids[0]);
    obs.uuid = uuid;
    SondaBleEvidence evidence = {.read_attempted=obs.read_attempted,.read_ok=obs.read_ok,
        .att_error=obs.att_error,.unpaired=obs.unpaired,.value_len=obs.value_len,
        .truncated=obs.truncated};
    SondaBleAssessment assessment = sonda_ble_assess(&evidence, NULL);
    obs.status = assessment.status == SondaBleObserved ? "observacao" : "inconclusivo";
    obs.reason = assessment.reason;
    furi_mutex_release(app->model_mutex);

    char path[80];
    snprintf(path, sizeof(path), APP_DATA_PATH("report-%08lX-%02lu.jsonl"),
             (unsigned long)app->session_id, (unsigned long)++app->save_index);
    File* file = storage_file_alloc(app->storage);
    bool opened = storage_file_open(file, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    bool saved = opened && sonda_ble_write_report(file_write, file, &session, &obs);
    if(opened) storage_file_close(file);
    storage_file_free(file);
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
    app->start_tick = furi_get_tick();
    app->session_id = furi_hal_random_get();
    app->model.supported = ble_scan_is_supported();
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
        } else if(app->gatt) {
            ble_gatt_tick(app->gatt);
            if(m->screen >= BleScreenServices) refresh_gatt(app);
            else if(m->scanning) refresh_scan(app);
        }
        furi_mutex_release(app->model_mutex);
        if(app->save_requested) {
            app->save_requested = false;
            save_report(app);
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
    volatile uint8_t* secret = app->model.gatt.value;
    for(size_t i=0; i<sizeof(app->model.gatt.value); i++) secret[i]=0;
    free(app);
    return 0;
}
