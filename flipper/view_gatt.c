#include "view.h"
#include "uuid.h"
#include "assessment.h"
#include <stdio.h>

static void state_line(Canvas* canvas, const BleGattInfo* g) {
    char line[32];
    SondaBleEvidence evidence = {
        .read_attempted = g->read_attempted,
        .read_ok = g->read_ok,
        .att_error = g->error_source == BleGattErrorAtt ? g->error : 0,
        .unpaired = !g->read_encrypted,
        .value_len = g->value_len,
        .truncated = g->truncated || g->value_overflow,
    };
    SondaBleAssessment assessment = sonda_ble_assess(&evidence, NULL);
    if(g->state == BleGattStateIdle) snprintf(line, sizeof(line), "Disconnected");
    else if(g->state == BleGattStateConnecting) snprintf(line, sizeof(line), "Connecting...");
    else if(g->state == BleGattStateBusy) snprintf(line, sizeof(line), "Querying...");
    else if(g->state == BleGattStateFailed) snprintf(line, sizeof(line), "Link failed 0x%02X", g->error);
    else if(assessment.protected_read)
        snprintf(line, sizeof(line), "Protected ATT 0x%02X", g->error);
    else if(g->error) {
        const char* source = g->error_source == BleGattErrorAtt ? "ATT" :
                             g->error_source == BleGattErrorStack ? "Stack" :
                             g->error_source == BleGattErrorHci ? "HCI" : "App";
        snprintf(line, sizeof(line), "%s error 0x%02X", source, g->error);
    }
    else if(g->read_ok) snprintf(line, sizeof(line), "Readable; policy needed");
    else snprintf(line, sizeof(line), "Connected");
    canvas_draw_str(canvas, 0, 62, line);
}

void ble_view_draw_gatt(Canvas* canvas, const BleViewModel* m) {
    const BleGattInfo* g = &m->gatt;
    char line[42];
    if(m->screen == BleScreenDumpProgress) {
        ble_view_header(canvas, "Bulk read", "Back cancel");
        snprintf(line, sizeof(line), "Saved %u / 128", m->dump_count);
        canvas_draw_str(canvas, 0, 25, line);
        snprintf(line, sizeof(line), "Service %u  char %u", m->dump_service + 1, m->dump_char + 1);
        canvas_draw_str(canvas, 0, 38, line);
        canvas_draw_str(canvas, 0, 52, m->dump_active ? "Reading selected peer" : "Stopped");
        state_line(canvas, g);
    } else if(m->screen == BleScreenServices) {
        ble_view_header(canvas, "Services", "<sec >bulk");
        for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
            size_t i = m->service_scroll + row;
            if(i >= g->service_count) break;
            ble_uuid_format(line, sizeof(line), g->services[i].uuid, g->services[i].uuid_len);
            ble_view_row(canvas, row, i == m->service_sel, line, NULL, NULL);
        }
        if(m->dump_status == 2) {
            snprintf(line, sizeof(line), "Bulk saved: %u", m->dump_count);
            canvas_draw_str(canvas, 0, 62, line);
        } else state_line(canvas, g);
    } else if(m->screen == BleScreenPairOptions) {
        static const char* modes[] = {"Just Works", "Show passkey", "Enter passkey", "Compare number"};
        ble_view_header(canvas, "Pairing mode", "Back services");
        for(size_t i = 0; i < COUNT_OF(modes); i++)
            ble_view_row(canvas, i, m->pair_option == i, modes[i], NULL, NULL);
        snprintf(line, sizeof(line), "Right bond:%s OK next", m->pair_bond ? "Y" : "N");
        canvas_draw_str(canvas, 0, 62, line);
    } else if(m->screen == BleScreenPairConfirm) {
        char addr[18];
        ble_view_format_addr(addr, m->peer.addr);
        ble_view_header(canvas, "Pair selected target?", NULL);
        canvas_draw_str(canvas, 0, 23, addr);
        canvas_draw_str(canvas, 0, 35, m->pair_bond ? "Flipper bond: Yes" : "Flipper bond: No");
        static const char* modes[] = {"Just Works", "Show code", "Enter code", "Compare number"};
        snprintf(line, sizeof(line), "Mode: %s", modes[m->pair_option]);
        canvas_draw_str(canvas, 0, 47, line);
        canvas_draw_str(canvas, 0, 62, "OK pair Back cancel");
    } else if(m->screen == BleScreenPairStatus) {
        ble_view_header(canvas, "BLE pairing", "Back cancel");
        if(g->pair_enter) {
            canvas_draw_str(canvas, 0, 23, "Enter phone passkey:");
            for(size_t i = 0; i < 6; i++) {
                snprintf(line, sizeof(line), "%u", m->pair_code[i]);
                canvas_draw_str(canvas, 24 + i * 12, 42, line);
                if(m->pair_digit == i) canvas_draw_frame(canvas, 21 + i * 12, 31, 10, 14);
            }
            canvas_draw_str(canvas, 0, 62, "Arrows edit OK send");
        } else if(g->pair_confirm) {
            snprintf(line, sizeof(line), "Compare %06lu", (unsigned long)g->pair_numeric);
            canvas_draw_str(canvas, 0, 29, line);
            canvas_draw_str(canvas, 0, 62, "OK yes Back no");
        } else if(g->pair_show) {
            snprintf(line, sizeof(line), "Phone code: %06lu", (unsigned long)g->pair_numeric);
            canvas_draw_str(canvas, 0, 30, line);
            canvas_draw_str(canvas, 0, 62, "Enter on phone");
        } else if(g->pair_state == 2) {
            canvas_draw_str(canvas, 0, 30, g->pair_encrypted ? "Encrypted" : "Pairing complete");
            canvas_draw_str(canvas, 0, 62, "Back services");
        } else if(g->pair_state == 3) {
            snprintf(line, sizeof(line), "Failed: 0x%02X", g->pair_reason);
            canvas_draw_str(canvas, 0, 30, line);
            canvas_draw_str(canvas, 0, 62, "Back services");
        } else {
            canvas_draw_str(canvas, 0, 30, "Waiting for peer...");
            canvas_draw_str(canvas, 0, 62, "Back cancel");
        }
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
    } else if(m->screen == BleScreenWriteActions) {
        static const char* labels[] = {
            "Write request", "Write no rsp", "Descriptor", "Notify on", "Indicate on", "Stream off"};
        ble_view_header(canvas, "Write actions", "Back cancel");
        uint8_t first = m->write_action >= BLE_VIEW_ROWS ? m->write_action - BLE_VIEW_ROWS + 1 : 0;
        for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
            size_t i = first + row;
            if(i >= COUNT_OF(labels)) break;
            bool available = m->char_sel < g->char_count &&
                (i == 0 ? (g->chars[m->char_sel].props & BLE_GATT_PROP_WRITE) :
                 i == 1 ? (g->chars[m->char_sel].props & BLE_GATT_PROP_WRITE_NR) :
                 i == 2 ? (g->descs_done && g->desc_count) :
                 i == 3 ? (g->cccd && (g->chars[m->char_sel].props & BLE_GATT_PROP_NOTIFY)) :
                 i == 4 ? (g->cccd && (g->chars[m->char_sel].props & BLE_GATT_PROP_INDICATE)) :
                          g->notifying);
            ble_view_row(canvas, row, i == m->write_action, labels[i], NULL, available ? "OK" : "-");
        }
        canvas_draw_str(canvas, 0, 62, "Explicit target only");
    } else if(m->screen == BleScreenWriteDescs) {
        ble_view_header(canvas, "Descriptors", "OK select");
        uint8_t first = m->desc_sel >= BLE_VIEW_ROWS ? m->desc_sel - BLE_VIEW_ROWS + 1 : 0;
        for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
            size_t i = first + row;
            if(i >= g->desc_count) break;
            ble_uuid_format(line, sizeof(line), g->descs[i].uuid, g->descs[i].uuid_len);
            char handle[8];
            snprintf(handle, sizeof(handle), "%04X", g->descs[i].handle);
            ble_view_row(canvas, row, i == m->desc_sel, line, NULL, handle);
        }
    } else if(m->screen == BleScreenWriteEdit || m->screen == BleScreenWriteConfirm) {
        ble_view_header(canvas, m->screen == BleScreenWriteConfirm ? "Confirm write" : "Edit hex", "Back cancel");
        snprintf(line, sizeof(line), "H:%04X  %u byte%s", m->write_handle, m->write_len,
                 m->write_len == 1 ? "" : "s");
        canvas_draw_str(canvas, 0, 23, line);
        char hex[18];
        uint8_t first = (m->write_nibble / 48) * 24;
        for(uint8_t row = 0; row < 3; row++) {
            uint8_t start = first + row * 8;
            if(start >= m->write_len) break;
            uint8_t count = MIN((uint8_t)(m->write_len - start), (uint8_t)8);
            for(uint8_t i = 0; i < count; i++) snprintf(&hex[i * 2], 3, "%02X", m->write_bytes[start + i]);
            hex[count * 2] = 0;
            canvas_draw_str(canvas, 0, 34 + row * 9, hex);
            if(m->screen == BleScreenWriteEdit && m->write_nibble / 16 == start / 8) {
                uint8_t col = m->write_nibble % 16;
                canvas_draw_frame(canvas, col * 6, 26 + row * 9, 7, 9);
            }
        }
        if(m->screen == BleScreenWriteConfirm) canvas_draw_str(canvas, 0, 62, "OK SEND / Back edit");
        else {
            snprintf(line, sizeof(line), "Nib %u/%u Hold OK", m->write_nibble + 1, m->write_len * 2);
            canvas_draw_str(canvas, 0, 62, line);
        }
    } else {
        ble_view_header(canvas, "Selected value", "Right actions");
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
        if(g->notifying) {
            snprintf(line, sizeof(line), "%s: %u events lost %lu", g->notify_mode == 2 ? "Ind" : "Notify",
                     g->stream_count, (unsigned long)g->stream_dropped);
            canvas_draw_str(canvas, 0, 62, line);
        } else if(g->write_done && g->write_confirmed) canvas_draw_str(canvas, 0, 62, "Write confirmed");
        else if(g->write_done) canvas_draw_str(canvas, 0, 62, "Write sent / no ACK");
        else if(m->report_status == 2) canvas_draw_str(canvas, 0, 62, "Report saved");
        else if(m->report_status == 3) canvas_draw_str(canvas, 0, 62, "SD/report failed");
        else state_line(canvas, g);
    }
}
