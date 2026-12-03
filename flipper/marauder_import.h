#pragma once
#include "scan_core.h"

// Load a bounded USB transfer of filtered SB1 frames from the app's SD directory.
// The file is never created by the Flipper; the host tool writes it explicitly.
bool sonda_marauder_import(BleScanCore* core, uint32_t tick, uint32_t* processed, uint32_t* malformed);
