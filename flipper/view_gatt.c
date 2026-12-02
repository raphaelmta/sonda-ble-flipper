#include "view.h"
#include "uuid.h"
#include "assessment.h"
#include <stdio.h>

static void state_line(Canvas* canvas, const BleGattInfo* g) {
    char line[32];
    SondaBleEvidence evidence = {
        .read_attempted = g->read_attempted,
        .read_ok = g->read_ok,
        .att_error = g->error,
        .unpaired = true,
        .value_len = g->value_len,
        .truncated = g->truncated || g->value_overflow,
    };
    SondaBleAssessment assessment = sonda_ble_assess(&evidence, NULL);
    if(g->state == BleGattStateConnecting) snprintf(line, sizeof(line), "Connecting...");
    else if(g->state == BleGattStateBusy) snprintf(line, sizeof(line), "Querying...");
    else if(g->state == BleGattStateFailed) snprintf(line, sizeof(line), "Link failed 0x%02X", g->error);
    else if(assessment.protected_read)
        snprintf(line, sizeof(line), "Protected ATT 0x%02X", g->error);
    else if(g->error) snprintf(line, sizeof(line), "ATT error 0x%02X", g->error);
    else if(g->read_ok) snprintf(line, sizeof(line), "Readable; policy needed");
    else snprintf(line, sizeof(line), "Connected");
    canvas_draw_str(canvas, 0, 62, line);
}

void ble_view_draw_gatt(Canvas* canvas, const BleViewModel* m) {
    const BleGattInfo* g = &m->gatt;
    char line[42];
    if(m->screen == BleScreenServices) {
        ble_view_header(canvas, "Services", "Back disconnect");
        for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
            size_t i = m->service_scroll + row;
            if(i >= g->service_count) break;
            ble_uuid_format(line, sizeof(line), g->services[i].uuid, g->services[i].uuid_len);
            ble_view_row(canvas, row, i == m->service_sel, line, NULL, NULL);
        }
        state_line(canvas, g);
    } else if(m->screen == BleScreenChars) {
        ble_view_header(canvas, "Characteristics", "OK select");
        for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
            size_t i = m->char_scroll + row;
            if(i >= g->char_count) break;
            ble_uuid_format(line, sizeof(line), g->chars[i].uuid, g->chars[i].uuid_len);
            ble_view_row(canvas, row, i == m->char_sel, line, NULL,
                         (g->chars[i].props & BLE_GATT_PROP_READ) ? "R" : "-");
        }
        state_line(canvas, g);
    } else {
        ble_view_header(canvas, "Selected value", "Back");
        if(m->char_sel < g->char_count) {
            ble_uuid_format(line, sizeof(line), g->chars[m->char_sel].uuid, g->chars[m->char_sel].uuid_len);
            canvas_draw_str(canvas, 0, 24, line);
            if(!(g->chars[m->char_sel].props & BLE_GATT_PROP_READ))
                canvas_draw_str(canvas, 0, 37, "Read not advertised");
            else if(g->value_updates) {
                snprintf(line, sizeof(line), "Read: %u bytes%s", g->value_len, g->truncated ? "+" : "");
                canvas_draw_str(canvas, 0, 37, line);
                canvas_draw_str(canvas, 0, 49, "Content kept in RAM only");
            } else canvas_draw_str(canvas, 0, 37, "OK read once");
        }
        if(m->report_status == 2) canvas_draw_str(canvas, 0, 62, "Report saved");
        else if(m->report_status == 3) canvas_draw_str(canvas, 0, 62, "SD/report failed");
        else state_line(canvas, g);
    }
}
