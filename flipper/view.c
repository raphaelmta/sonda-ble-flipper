#include "view.h"
#include "vendor.h"

#include <stdio.h>

void ble_view_header(Canvas* canvas, const char* left, const char* right) {
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 0, 8, left);
    if(right) canvas_draw_str_aligned(canvas, 127, 8, AlignRight, AlignBottom, right);
    canvas_draw_line(canvas, 0, 10, 127, 10);
}

void ble_view_row(
    Canvas* canvas,
    size_t row,
    bool selected,
    const char* left,
    const char* mid,
    const char* right) {
    int32_t y = BLE_VIEW_LIST_Y0 + row * BLE_VIEW_ROW_H;
    if(selected) {
        canvas_draw_box(canvas, 0, y - 8, 128, BLE_VIEW_ROW_H);
        canvas_set_color(canvas, ColorWhite);
    }
    canvas_draw_str(canvas, 2, y, left);
    if(mid) canvas_draw_str_aligned(canvas, 88, y, AlignRight, AlignBottom, mid);
    if(right) canvas_draw_str_aligned(canvas, 126, y, AlignRight, AlignBottom, right);
    canvas_set_color(canvas, ColorBlack);
}

void ble_view_format_addr(char* buf, const uint8_t* addr) {
    snprintf(
        buf,
        18,
        "%02X:%02X:%02X:%02X:%02X:%02X",
        addr[5],
        addr[4],
        addr[3],
        addr[2],
        addr[1],
        addr[0]);
}

static void ble_view_draw_unsupported(Canvas* canvas) {
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 64, 4, AlignCenter, AlignTop, "No BLE scan support");
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 22, AlignCenter, AlignTop, "Radio runs light stack");
    canvas_draw_str_aligned(canvas, 64, 32, AlignCenter, AlignTop, "(peripheral only).");
    canvas_draw_str_aligned(
        canvas, 64, 42, AlignCenter, AlignTop, "Flash full stack + patched fw");
}

static void ble_view_draw_list(Canvas* canvas, const BleViewModel* model) {
    char line[32];
    if(model->scanning) {
        snprintf(line, sizeof(line), "%c %u rsp%lu l%lu", model->scan_mode == BleScanMarauderUsb ? 'U' : model->scan_mode == BleScanMarauder ? 'M' : model->scan_mode == BleScanActive ? 'A' : 'P', model->count,
                 (unsigned long)model->metrics.scan_responses,
                 (unsigned long)(model->metrics.dropped + model->metrics.malformed));
    } else {
        snprintf(line, sizeof(line), "%c scan failed: 0x%02X", model->scan_mode == BleScanMarauderUsb ? 'U' : model->scan_mode == BleScanMarauder ? 'M' : model->scan_mode == BleScanActive ? 'A' : 'P', model->scan_status);
    }
    ble_view_header(canvas, line, model->auto_profile_active ? "AUTO" : "<info");

    if(model->count == 0) {
        canvas_draw_str_aligned(
            canvas, 64, 36, AlignCenter, AlignCenter,
            model->scanning ? "Listening..." : "OK retry / Back exit");
        return;
    }

    for(size_t row = 0; row < BLE_VIEW_ROWS; row++) {
        size_t i = model->scroll + row;
        if(i >= model->count) break;
        const BleDevice* dev = &model->devices[i];
        // 14 chars end at x 86, clearing a "-100.0" (6 chars) right column from x 90
        char label[15];
        ble_vendor_display_name(label, sizeof(label), dev);
        // one strength per row: the smoothed average, which is also the sort key
        snprintf(line, sizeof(line), "%.1f", (double)dev->rssi_avg);
        ble_view_row(canvas, row, i == model->selected, label, NULL, line);
    }
}

static void ble_view_draw_detail(Canvas* canvas, const BleViewModel* model) {
    const BleDevice* dev = &model->peer;
    char line[40];

    canvas_set_font(canvas, FontPrimary);
    ble_vendor_display_name(line, 20, dev);
    canvas_draw_str(canvas, 0, 10, line);

    canvas_set_font(canvas, FontSecondary);
    ble_view_format_addr(line, dev->addr);
    canvas_draw_str(canvas, 0, 21, line);
    canvas_draw_str(canvas, 104, 21, dev->addr_type ? "rand" : "pub");
    const char* vendor = ble_vendor_label(dev);
    if(dev->company != BLE_SCAN_NO_COMPANY) {
        snprintf(line, sizeof(line), "%s  co 0x%04X", vendor ? vendor : "?", dev->company);
    } else {
        snprintf(line, sizeof(line), "%s", vendor ? vendor : "no vendor data");
    }
    canvas_draw_str(canvas, 0, 31, line);

    snprintf(line, sizeof(line), "RSSI %d avg %.1f", dev->rssi, (double)dev->rssi_avg);
    canvas_draw_str(canvas, 0, 41, line);
    if(dev->external)
        snprintf(line, sizeof(line), "%s SID %u PHY %u/%u", dev->legacy ? "Legacy" : "Extended", dev->sid, dev->primary_phy, dev->secondary_phy);
    else snprintf(
        line,
        sizeof(line),
        "n %lu %s rsp:%c",
        dev->seen_count,
        dev->connectable ? "conn" : "scan", dev->scan_rsp ? 'Y' : 'N');
    canvas_draw_str(canvas, 0, 51, line);
    // the page switch needs a key hint, not just the "1/2" counter
    if(model->report_status == 2) canvas_draw_str(canvas, 0, 62, "Report saved");
    else if(model->report_status == 3) canvas_draw_str(canvas, 0, 62, "SD/report failed");
    else canvas_draw_str(canvas, 0, 62, dev->external ? "Hold OK save" : dev->connectable ? "OK conn" : "Scan only");
    if(!model->report_status && !dev->external)
        canvas_draw_str_aligned(canvas, 127, 62, AlignRight, AlignBottom, "Right auto");
}

// "mf 4C 00 19" style dump, "-" when empty. buf 40 is enough
static void ble_view_hex(
    char* buf,
    size_t size,
    const char* tag,
    const uint8_t* data,
    size_t len,
    size_t offset,
    size_t max) {
    size_t used = MIN((size_t)snprintf(buf, size, "%s", tag), size - 1);
    size_t end = MIN(offset + max, len);
    if(end == offset) {
        snprintf(buf + used, size - used, " -");
        return;
    }
    for(size_t i = offset; i < end && used + 4 < size; i++) {
        used += snprintf(buf + used, size - used, " %02X", data[i]);
    }
}

static void ble_view_draw_vendor(Canvas* canvas, const BleViewModel* model) {
    const BleDevice* dev = &model->peer;
    char line[40];

    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 0, 10, "Vendor data");
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 127, 10, AlignRight, AlignBottom, "Up/Dn 2/3");

    if(dev->company != BLE_SCAN_NO_COMPANY) {
        const char* name = ble_vendor_company_name(dev->company);
        snprintf(line, sizeof(line), "co %04X %s", dev->company, name ? name : "?");
    } else {
        snprintf(line, sizeof(line), "co none");
    }
    canvas_draw_str(canvas, 0, 21, line);

    ble_view_hex(line, sizeof(line), "mf", dev->mf, dev->mf_len, 0, 6);
    canvas_draw_str(canvas, 0, 31, line);
    int32_t y = 31;
    if(dev->mf_len > 6) {
        ble_view_hex(line, sizeof(line), "mf", dev->mf, dev->mf_len, 6, 6);
        y += 10;
        canvas_draw_str(canvas, 0, y, line);
    }

    y += 10;
    if(dev->sd_uuid) {
        size_t used = snprintf(line, sizeof(line), "sd %04X", dev->sd_uuid);
        for(uint8_t i = 0; i < dev->sd_len && used + 4 < sizeof(line); i++) {
            used += snprintf(line + used, sizeof(line) - used, " %02X", dev->sd[i]);
        }
    } else {
        snprintf(line, sizeof(line), "sd -");
    }
    canvas_draw_str(canvas, 0, y, line);

    y += 10;
    line[0] = '\0';
    size_t used = 0;
    for(uint8_t i = 0; i < dev->uuid_count && used + 6 < sizeof(line); i++) {
        used +=
            snprintf(line + used, sizeof(line) - used, "%s%04X", i ? " " : "uu ", dev->uuids[i]);
    }
    canvas_draw_str(canvas, 0, y, dev->uuid_count ? line : "uu -");
}

static void ble_view_draw_uuids(Canvas* canvas, const BleViewModel* model) {
    const BleDevice* dev = &model->peer;
    char line[40];
    ble_view_header(canvas, "Advertised UUIDs", "3/3");
    if(dev->uuid_count) {
        size_t used = snprintf(line, sizeof(line), "16: %04X", dev->uuids[0]);
        for(uint8_t i=1;i<dev->uuid_count && used+6<sizeof(line);i++)
            used += snprintf(line+used, sizeof(line)-used, " %04X", dev->uuids[i]);
        canvas_draw_str(canvas, 0, 22, line);
    } else canvas_draw_str(canvas, 0, 22, "16: none");
    if(dev->uuid32_count) {
        snprintf(line, sizeof(line), "32: %08lX", (unsigned long)dev->uuids32[0]);
        canvas_draw_str(canvas, 0, 32, line);
    } else canvas_draw_str(canvas, 0, 32, "32: none");
    if(dev->uuid128_count) {
        char hex[33];
        for(size_t i=0;i<16;i++) snprintf(&hex[i*2], 3, "%02X", dev->uuids128[0][15-i]);
        hex[32]='\0';
        snprintf(line, sizeof(line), "128: %.16s", hex);
        canvas_draw_str(canvas, 0, 42, line);
        canvas_draw_str(canvas, 0, 52, hex+16);
    } else canvas_draw_str(canvas, 0, 42, "128: none");
    if(dev->uuid_truncated || dev->name_truncated)
        canvas_draw_str(canvas, 0, 62, "Some fields truncated");
}

void ble_view_draw(Canvas* canvas, const BleViewModel* model) {
    canvas_clear(canvas);
    if(!model->supported) {
        ble_view_draw_unsupported(canvas);
    } else if(model->screen == BleScreenMode) {
        ble_view_header(canvas, "Choose BLE scan", NULL);
        canvas_draw_str(canvas, 0, 24, model->scan_mode == BleScanPassive ? "> Passive" : "  Passive");
        canvas_draw_str(canvas, 0, 36, model->scan_mode == BleScanActive ? "> Active" : "  Active");
        canvas_draw_str(canvas, 0, 48, model->scan_mode == BleScanMarauder ? "> Marauder GPIO" : "  Marauder GPIO");
        canvas_draw_str(canvas, 0, 60, model->scan_mode == BleScanMarauderUsb ? "> Marauder USB" : "  Marauder USB");
    } else if(model->screen == BleScreenRadioConfirm) {
        ble_view_header(canvas, "Use radio for scan?", NULL);
        canvas_draw_str(canvas, 0, 26, "Flipper BT pauses");
        canvas_draw_str(canvas, 0, 38, "Phone link may drop");
        canvas_draw_str(canvas, 0, 50, "Restored when you exit");
        canvas_draw_str(canvas, 0, 62, "OK start  Back exit");
    } else if(model->screen == BleScreenDetail) {
        if(model->detail_page == 2) {
            ble_view_draw_uuids(canvas, model);
        } else if(model->detail_page) {
            ble_view_draw_vendor(canvas, model);
        } else {
            ble_view_draw_detail(canvas, model);
        }
    } else if(model->screen == BleScreenConfirm) {
        char addr[18];
        ble_view_format_addr(addr, model->peer.addr);
        ble_view_header(canvas, "Connect to own target?", NULL);
        canvas_draw_str(canvas, 0, 26, addr);
        canvas_draw_str(canvas, 0, 38, "Only your named device");
        canvas_draw_str(canvas, 0, 62, "OK yes   Back cancel");
    } else if(model->screen == BleScreenSaveConfirm) {
        ble_view_header(canvas, "Save own target?", NULL);
        canvas_draw_str(canvas, 0, 28, "Selected target only");
        canvas_draw_str(canvas, 0, 40, "MAC and raw hex saved");
        canvas_draw_str(canvas, 0, 62, "OK save  Back cancel");
    } else if(model->screen == BleScreenAutoConfirm) {
        char addr[18];
        ble_view_format_addr(addr, model->peer.addr);
        ble_view_header(canvas, "Auto connect target?", NULL);
        canvas_draw_str(canvas, 0, 24, addr);
        canvas_draw_str(canvas, 0, 36, "Exact MAC + addr type");
        canvas_draw_str(canvas, 0, 48, "Max 3 failed tries");
        canvas_draw_str(canvas, 0, 62, "OK enable Back cancel");
    } else if(model->screen == BleScreenDumpConfirm) {
        ble_view_header(canvas, "Read all own target?", NULL);
        canvas_draw_str(canvas, 0, 25, "Readable chars only");
        canvas_draw_str(canvas, 0, 37, "Max 128 x 512 bytes");
        canvas_draw_str(canvas, 0, 49, "No auto pairing");
        canvas_draw_str(canvas, 0, 62, "OK start Back cancel");
    } else if(model->screen == BleScreenInfo) {
        ble_view_draw_info(canvas, model);
    } else if(model->screen >= BleScreenServices) {
        ble_view_draw_gatt(canvas, model);
    } else {
        ble_view_draw_list(canvas, model);
    }
}
