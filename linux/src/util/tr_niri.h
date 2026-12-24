#pragma once

#include "tr_capture.h"

bool tr_niri_detect(void);
void tr_niri_enrich_displays(tr_display_t *displays, int count);
void tr_niri_wake_dpms(void);
