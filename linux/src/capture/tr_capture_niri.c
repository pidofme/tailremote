#include "util/tr_niri.h"
#include "tr_json.h"
#include "tr_proc.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

bool tr_niri_detect(void) {
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    for (const char *p = desktop; p && *p; ) {
        size_t len = strcspn(p, ":");
        if (len == 4 && strncasecmp(p, "niri", len) == 0) return true;
        p += len;
        if (*p) ++p;
    }
    const char *sock = getenv("NIRI_SOCKET");
    return (!desktop || !*desktop) && sock && *sock;
}

static tr_jv_t *query(const char *request) {
    const char *argv[] = {"niri", "msg", "-j", request, NULL};
    char *json = NULL;
    size_t len = 0;
    int status = -1;
    tr_jv_t *root = NULL;
    if (tr_proc_capture(argv, 500, 1024 * 1024, false, &json, &len, &status) == 0 &&
        status == 0 && json) {
        root = tr_json_parse(json, len);
    }
    free(json);
    return root;
}

static int layout_order(const void *lhs, const void *rhs) {
    const tr_display_t *a = lhs, *b = rhs;
    if (a->y != b->y) return a->y < b->y ? -1 : 1;
    if (a->x != b->x) return a->x < b->x ? -1 : 1;
    return strcmp(a->id, b->id);
}

/* Keep Wayland authoritative for availability, pixel sizes and refresh rates.
 * Niri rounds fractional logical sizes differently from xdg-output. */
void tr_niri_enrich_displays(tr_display_t *displays, int count) {
    if (count <= 0 || !tr_niri_detect()) return;
    if (count == 1 && displays[0].scale == 1.0f) return;
    const char *sock = getenv("NIRI_SOCKET");
    tr_jv_t *focus = sock && *sock ? query("focused-output") : NULL;
    const char *name = tr_jv_str(tr_jv_get(focus, "name"), "");
    tr_jv_t *outputs = count > 1 && sock && *sock ? query("outputs") : NULL;
    qsort(displays, (size_t)count, sizeof(*displays), layout_order);
    int primary = 0;
    for (int i = 0; i < count; ++i) {
        tr_display_t *d = &displays[i];
        bool focused = strcmp(d->id, name) == 0;
        if (focused) primary = i;
        d->primary = false;
        const tr_jv_t *output = tr_jv_get(outputs, d->id);
        if (!output && focused) output = focus;
        const tr_jv_t *logical = tr_jv_get(output, "logical");
        const tr_jv_t *width = tr_jv_get(logical, "width");
        const tr_jv_t *height = tr_jv_get(logical, "height");
        if (!tr_jv_is_int(width) || !tr_jv_is_int(height)) continue;
        int64_t w = tr_jv_i64(width, 0), h = tr_jv_i64(height, 0);
        double scale = tr_jv_num(tr_jv_get(logical, "scale"), 0);
        /* Ignore an IPC snapshot taken after a mode switch. */
        if (w > 0 && w <= INT32_MAX && h > 0 && h <= INT32_MAX && scale > 0 && scale <= 16 &&
            fabs(d->width / scale - w) <= 1 && fabs(d->height / scale - h) <= 1) {
            d->logical_width = (int32_t)w;
            d->logical_height = (int32_t)h;
            d->scale = (float)scale;
        }
    }
    displays[primary].primary = true;
    tr_json_free(outputs);
    tr_json_free(focus);
}

void tr_niri_wake_dpms(void) {
    const char *sock = getenv("NIRI_SOCKET");
    if (!sock || !*sock) return;
    const char *argv[] = {"niri", "msg", "action", "power-on-monitors", NULL};
    (void)tr_proc_capture(argv, 500, 4096, false, NULL, NULL, NULL);
}
