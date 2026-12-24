#ifndef NFC_SERVICE_H
#define NFC_SERVICE_H

#include "nfc_types.h"

void nfc_service_fetch_presets(PresetCollection *presets);

bool nfc_service_check_presets(PresetCollection *presets);

// Platform-specific recovery instructions for the current music connection.
const char *nfc_service_connection_help(PresetLoadError error);

void nfc_service_shutdown(void);

bool nfc_service_select_preset(Preset *preset);

#endif
