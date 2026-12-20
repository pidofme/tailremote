#include "tr_capture_internal.h"
#include "tr_json.h"
#include "tr_proc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static tr_jv_t *niri_query(const char *request) {
    const char *argv[] = {"niri", "msg", "-j", request, NULL};
    char *json = NULL;
    size_t len = 0;
    int status = -1;
    tr_jv_t *root = NULL;
    if (tr_proc_capture(argv, 1000, 1024 * 1024, false, &json, &len, &status) == 0 &&
        status == 0 && json) {
        root = tr_json_parse(json, len);
    }
    free(json);
    return root;
}

void tr_niri_wake_dpms(void) {
    const char *argv[] = {"niri", "msg", "action", "power-on-monitors", NULL};
    (void)tr_proc_capture(argv, 1000, 4096, false, NULL, NULL, NULL);
}

static bool parse_output(const tr_jv_t *output, tr_display_t *d) {
    const char *id = tr_jv_str(tr_jv_get(output, "name"), "");
    const tr_jv_t *logical = tr_jv_get(output, "logical");
    const tr_jv_t *current = tr_jv_get(output, "current_mode");
    const tr_jv_t *modes = tr_jv_get(output, "modes");
    /* Disabled connectors have no current mode or logical geometry. */
    if (!*id || strlen(id) >= sizeof(d->id) || !tr_jv_is_obj(logical) ||
        !tr_jv_is_int(current) || !tr_jv_is_arr(modes)) return false;
    int64_t index = tr_jv_i64(current, -1);
    if (index < 0 || (uint64_t)index >= tr_jv_len(modes)) return false;

    const tr_jv_t *mode = tr_jv_at(modes, (size_t)index);
    int64_t w = tr_jv_i64(tr_jv_get(mode, "width"), 0);
    int64_t h = tr_jv_i64(tr_jv_get(mode, "height"), 0);
    int64_t lw = tr_jv_i64(tr_jv_get(logical, "width"), 0);
    int64_t lh = tr_jv_i64(tr_jv_get(logical, "height"), 0);
    int64_t x = tr_jv_i64(tr_jv_get(logical, "x"), 0);
    int64_t y = tr_jv_i64(tr_jv_get(logical, "y"), 0);
    double scale = tr_jv_num(tr_jv_get(logical, "scale"), 1.0);
    if (w <= 0 || w > INT32_MAX || h <= 0 || h > INT32_MAX ||
        lw <= 0 || lw > INT32_MAX || lh <= 0 || lh > INT32_MAX ||
        x < INT32_MIN || x > INT32_MAX || y < INT32_MIN || y > INT32_MAX ||
        !isfinite(scale) || scale <= 0 || scale > 16) return false;

    int64_t mhz = tr_jv_i64(tr_jv_get(mode, "refresh_rate"), 0);
    d->x = (int32_t)x;
    d->y = (int32_t)y;
    /* Niri screencopy returns native mode pixels. Only the logical rectangle
     * includes output transforms. Niri applies them to the bound pointer. */
    d->width = (int32_t)w;
    d->height = (int32_t)h;
    d->logical_width = (int32_t)lw;
    d->logical_height = (int32_t)lh;
    d->scale = (float)scale;
    d->refresh_hz = mhz > 0 && mhz <= INT32_MAX ? (int32_t)((mhz + 500) / 1000) : 0;
    const char *model = tr_jv_str(tr_jv_get(output, "model"), "");
    snprintf(d->id, sizeof(d->id), "%s", id);
    snprintf(d->name, sizeof(d->name), "%s%s%s", id, *model ? " - " : "", model);
    return true;
}

/* Niri returns a map whose iteration order may change between requests. */
static bool comes_before(const tr_display_t *a, const tr_display_t *b) {
    if (a->y != b->y) return a->y < b->y;
    if (a->x != b->x) return a->x < b->x;
    return strcmp(a->id, b->id) < 0;
}

int tr_niri_list_displays(tr_display_t *out, int max_out) {
    tr_jv_t *outputs = niri_query("outputs");
    if (!tr_jv_is_obj(outputs)) {
        tr_json_free(outputs);
        return -1;
    }

    int count = 0;
    for (size_t i = 0; i < tr_jv_len(outputs); ++i) {
        tr_display_t d = {0};
        if (!parse_output(outputs->u.obj.pairs[i].val, &d)) continue;
        /* Keep the first max_out connectors in layout order even when full. */
        int pos = count;
        while (pos > 0 && comes_before(&d, &out[pos - 1])) {
            if (pos < max_out) out[pos] = out[pos - 1];
            --pos;
        }
        if (pos < max_out) out[pos] = d;
        if (count < max_out) ++count;
    }
    tr_json_free(outputs);
    if (!count) return 0;

    tr_jv_t *focus = count > 1 ? niri_query("focused-output") : NULL;
    const char *name = tr_jv_str(tr_jv_get(focus, "name"), "");
    int primary = 0;
    for (int i = 0; i < count; ++i) {
        if (strcmp(out[i].id, name) == 0) primary = i;
    }
    out[primary].primary = true;
    tr_json_free(focus);
    return count;
}
