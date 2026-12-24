#include "util/tr_niri.h"
#include "tr_proc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s\n", __LINE__, #c); exit(1); } } while (0)

static const char *focused = "{\"name\":\"DP-3\"}";
static const char *outputs =
    "{\"eDP-1\":{\"logical\":{\"width\":1645,\"height\":1028,\"scale\":1.75}},"
    "\"DP-3\":{\"logical\":{\"width\":3413,\"height\":1440,\"scale\":1.5}},"
    "\"DP-2\":{\"logical\":null}}";
static int calls;
static bool woke;

int tr_proc_capture(const char *const *argv, int timeout, size_t limit, bool merge,
                    char **buf, size_t *len, int *status) {
    CHECK(timeout > 0 && limit > 0 && !merge);
    CHECK(!strcmp(argv[0], "niri") && !strcmp(argv[1], "msg") && !argv[4]);
    ++calls;
    if (!strcmp(argv[2], "action")) {
        CHECK(!strcmp(argv[3], "power-on-monitors"));
        woke = true;
        return 0;
    }
    CHECK(!strcmp(argv[2], "-j"));
    bool focus = !strcmp(argv[3], "focused-output");
    CHECK(focus || !strcmp(argv[3], "outputs"));
    const char *reply = focus ? focused : outputs;
    if (!reply) return -1;
    *buf = strdup(reply);
    *len = strlen(reply);
    *status = 0;
    return 0;
}

int main(void) {
    tr_display_t d[] = {
        {.id="eDP-1", .x=3414, .y=1080, .width=2880, .height=1800, .primary=true},
        {.id="DP-3", .y=1080, .width=5120, .height=2160, .refresh_hz=180},
        {.id="DP-1", .x=-30, .width=2560, .height=1080, .scale=1},
    };
    setenv("NIRI_SOCKET", "/test/socket", 1);
    setenv("XDG_CURRENT_DESKTOP", "not-niri", 1);
    tr_niri_enrich_displays(d, 3);
    CHECK(!calls && !strcmp(d[0].id, "eDP-1"));
    unsetenv("XDG_CURRENT_DESKTOP");
    CHECK(tr_niri_detect());
    setenv("XDG_CURRENT_DESKTOP", "custom:Niri:wayland", 1);
    tr_niri_enrich_displays(d, 3);
    CHECK(!strcmp(d[0].id, "DP-1") && d[0].scale == 1);
    CHECK(!strcmp(d[1].id, "DP-3") && d[1].refresh_hz == 180 && d[1].scale == 1.5f);
    CHECK(d[1].logical_width == 3413 && d[1].logical_height == 1440);
    CHECK(d[2].logical_width == 1645 && d[2].logical_height == 1028 && d[2].scale == 1.75f);
    CHECK(!d[0].primary && d[1].primary && !d[2].primary);
    tr_niri_wake_dpms();
    CHECK(woke);

    /* Stale metadata and IPC failures cannot replace the Wayland inventory. */
    focused = "{\"name\":\"DP-2\"}";
    outputs = "{\"DP-1\":{\"logical\":{\"width\":640,\"height\":480,\"scale\":2}}}";
    tr_niri_enrich_displays(d, 3);
    CHECK(d[0].primary && !d[1].primary && !d[2].primary && d[0].scale == 1);
    outputs = "bad json";
    focused = NULL;
    tr_niri_enrich_displays(d, 3);
    CHECK(d[0].primary && d[0].width == 2560);
    unsetenv("NIRI_SOCKET");
    calls = 0;
    tr_niri_enrich_displays(d, 3);
    CHECK(!calls && d[0].primary && d[1].width == 5120);
    return 0;
}
