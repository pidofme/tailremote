#pragma once

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static inline bool tr_niri_detect(void) {
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    for (const char *p = desktop; p && *p; ) {
        size_t len = strcspn(p, ":");
        if (len == 4 && strncasecmp(p, "niri", len) == 0) return true;
        if (len == 8 && strncasecmp(p, "hyprland", len) == 0) return false;
        p += len;
        if (*p) ++p;
    }
    const char *sock = getenv("NIRI_SOCKET");
    const char *hypr = getenv("HYPRLAND_INSTANCE_SIGNATURE");
    return sock && *sock && !(hypr && *hypr);
}
