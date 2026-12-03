#include "marauder_import.h"
#include "marauder_wire.h"
#include <storage/storage.h>
#include <string.h>

#define IMPORT_PATH APP_DATA_PATH("marauder-import.sb1")
#define IMPORT_MAX_BYTES (64 * 1024)
#define IMPORT_MAX_FRAMES 256

bool sonda_marauder_import(BleScanCore* core, uint32_t tick, uint32_t* processed, uint32_t* malformed) {
    if(!core || !processed || !malformed) return false;
    *processed = *malformed = 0;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    bool opened = storage_file_open(file, IMPORT_PATH, FSAM_READ, FSOM_OPEN_EXISTING);
    if(!opened) {
        storage_file_free(file);
        furi_record_close(RECORD_STORAGE);
        return false;
    }
    SondaWireReport* report = malloc(sizeof(SondaWireReport));
    char* line = malloc(SONDA_WIRE_LINE_MAX + 1);
    if(!report || !line) {
        free(report); free(line);
        storage_file_close(file);
        storage_file_free(file);
        furi_record_close(RECORD_STORAGE);
        return false;
    }
    uint8_t block[256];
    size_t line_len = 0, total = 0;
    uint32_t frames = 0;
    bool overflow = false;
    while(total < IMPORT_MAX_BYTES && frames < IMPORT_MAX_FRAMES) {
        size_t count = storage_file_read(file, block, sizeof(block));
        if(!count) break;
        total += count;
        for(size_t i = 0; i < count && frames < IMPORT_MAX_FRAMES; i++) {
            char c = block[i];
            if(c == '\n') {
                frames++;
                if(line_len && line[line_len - 1] == '\r') line_len--;
                if(!overflow && sonda_wire_parse(line, line_len, report) &&
                   ble_scan_core_accept_external(core, report, tick)) ++*processed;
                else ++*malformed;
                line_len = 0;
                overflow = false;
            } else if(!overflow) {
                if(line_len < SONDA_WIRE_LINE_MAX) line[line_len++] = c;
                else overflow = true;
            }
        }
    }
    if(line_len || overflow || total >= IMPORT_MAX_BYTES) ++*malformed;
    free(report); free(line);
    storage_file_close(file);
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
    return true;
}
