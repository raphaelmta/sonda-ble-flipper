#include "view.h"

#include <stdio.h>

typedef struct {
    const char* title;
    const char* lines[5];
} BleInfoPage;

// lines must stay under 22 chars: FontSecondary is 6 px wide
static const BleInfoPage pages[BLE_INFO_PAGES] = {
    {"Scan modes", {"Passive: listen only", "Active: sends", "SCAN_REQ nearby", "rsp = reply events", "Rsp:N proves nothing"}},
    {"Coverage", {"Legacy BLE only", "No Classic or extended", "Silent phones absent", "Inventory keeps 60s", "GATT needs recent 15s"}},
    {"Signal", {"RSSI in dBm is", "approximate distance", "and not an attack or", "a security finding.", "Rotating addr = new ID"}},
    {"Inventory", {"Name and UUID are", "broadcast metadata.", "They do not reveal", "installed apps or", "private photos."}},
    {"Own targets", {"OK opens details.", "OK asks to connect.", "Hold OK saves JSONL", "for selected target", "only."}},
    {"GATT", {"Select a value; right", "opens write actions.", "Hex send needs OK.", "CCCD streams last", "30s, up to 64 evt."}},
    {"Interpretation", {"Auth error = barrier", "Readable != a flaw", "Need owner policy,", "expected auth and", "repeatable evidence."}},
};

void ble_view_draw_info(Canvas* canvas, const BleViewModel* model) {
    const BleInfoPage* page = &pages[model->info_page % BLE_INFO_PAGES];
    char counter[8];
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 0, 10, page->title);
    canvas_set_font(canvas, FontSecondary);
    snprintf(counter, sizeof(counter), "%u/%u", model->info_page + 1, BLE_INFO_PAGES);
    canvas_draw_str_aligned(canvas, 127, 10, AlignRight, AlignBottom, counter);
    for(size_t i = 0; i < COUNT_OF(page->lines); i++) {
        canvas_draw_str(canvas, 0, 22 + i * 10, page->lines[i]);
    }
}
