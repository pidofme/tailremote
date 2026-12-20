#include "capture/tr_capture_internal.h"
#include "tr_proc.h"
#include "util/tr_niri.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

/* Deliberately unordered, with a disabled connector and a non-default mode. */
static const char k_outputs[] =
    "{"
    "\"eDP-1\":{\"name\":\"eDP-1\",\"model\":\"Panel\",\"modes\":[{\"width\":2880,\"height\":1800,"
    "\"refresh_rate\":120000}],\"current_mode\":0,\"logical\":{\"x\":3414,\"y\":1080,\"width\":1645,"
    "\"height\":1028,\"scale\":1.75,\"transform\":\"Normal\"}},"
    "\"DP-3\":{\"name\":\"DP-3\",\"model\":\"S009\",\"modes\":[{\"width\":1920,\"height\":1080,"
    "\"refresh_rate\":60000},{\"width\":5120,\"height\":2160,\"refresh_rate\":180000}],"
    "\"current_mode\":1,\"logical\":{\"x\":0,\"y\":1080,\"width\":3413,\"height\":1440,\"scale\":1.5,"
    "\"transform\":\"Normal\"}},"
    "\"DP-2\":{\"name\":\"DP-2\",\"current_mode\":null,\"logical\":null},"
    "\"DP-1\":{\"name\":\"DP-1\",\"model\":\"LG HDR WFHD\",\"modes\":[{\"width\":2560,\"height\":1080,"
    "\"refresh_rate\":74991}],\"current_mode\":0,\"logical\":{\"x\":-30,\"y\":0,\"width\":2560,"
    "\"height\":1080,\"scale\":1,\"transform\":\"Normal\"}}"
    "}";

static const char *outputs = k_outputs;
static const char *focus = "{\"name\":\"DP-3\"}";
static bool woke;

/* Exercise the full dispatch path without a live compositor or child processes. */
int tr_proc_capture(const char *const *argv, int timeout_ms, size_t max_bytes,
                    bool merge_stderr, char **buf, size_t *len, int *status) {
    CHECK(timeout_ms > 0 && max_bytes > 0 && !merge_stderr);
    CHECK(strcmp(argv[0], "niri") == 0 && strcmp(argv[1], "msg") == 0);
    CHECK(argv[3] && !argv[4]);
    if (strcmp(argv[2], "action") == 0) {
        CHECK(strcmp(argv[3], "power-on-monitors") == 0);
        woke = true;
        return 0;
    }
    CHECK(strcmp(argv[2], "-j") == 0);
    bool list = strcmp(argv[3], "outputs") == 0;
    CHECK(list || strcmp(argv[3], "focused-output") == 0);
    const char *reply = list ? outputs : focus;
    if (!reply) return -1;
    *buf = strdup(reply);
    *len = strlen(reply);
    *status = 0;
    return 0;
}

int main(void) {
    CHECK(unsetenv("HYPRLAND_INSTANCE_SIGNATURE") == 0);
    CHECK(unsetenv("NIRI_SOCKET") == 0);
    CHECK(setenv("XDG_CURRENT_DESKTOP", "not-niri", 1) == 0);
    CHECK(!tr_niri_detect());
    CHECK(setenv("NIRI_SOCKET", "/test/niri.sock", 1) == 0);
    CHECK(tr_niri_detect());
    CHECK(setenv("XDG_CURRENT_DESKTOP", "Hyprland", 1) == 0);
    CHECK(!tr_niri_detect());
    CHECK(unsetenv("NIRI_SOCKET") == 0);
    CHECK(setenv("XDG_CURRENT_DESKTOP", "custom:Niri:wayland", 1) == 0);
    CHECK(tr_niri_detect());

    tr_display_t d[4];
    CHECK(tr_capture_list_displays(d, 4) == 3);
    CHECK(strcmp(d[0].id, "DP-1") == 0 && d[0].x == -30 && d[0].refresh_hz == 75);
    CHECK(strcmp(d[1].id, "DP-3") == 0 && d[1].y == 1080 && d[1].scale == 1.5f);
    CHECK(d[1].width == 5120 && d[1].height == 2160 && d[1].refresh_hz == 180);
    CHECK(d[1].logical_width == 3413 && d[1].logical_height == 1440);
    CHECK(strcmp(d[2].id, "eDP-1") == 0 && d[2].scale == 1.75f);
    CHECK(d[2].logical_width == 1645 && d[2].logical_height == 1028);
    CHECK(!d[0].primary && d[1].primary && !d[2].primary);
    CHECK(tr_capture_has_display("DP-3") && !tr_capture_has_display("DP-2"));
    CHECK(!tr_capture_supports_headless());
    bool created = true;
    CHECK(tr_capture_ensure_headless(1280, 720, 60, 1, NULL, 0, &created) < 0 && !created);
    CHECK(tr_capture_remove_headless("TAILREMOTE") < 0);
    tr_capture_wake_dpms();
    CHECK(woke);

    focus = NULL;
    CHECK(tr_capture_list_displays(d, 4) == 3 && d[0].primary && !d[1].primary);
    CHECK(tr_capture_list_displays(d, 1) == 1 && d[0].primary);
    CHECK(strcmp(d[0].id, "DP-1") == 0);
    outputs = "{\"DP-1\":{\"name\":\"DP-1\",\"current_mode\":0,"
              "\"modes\":[{\"width\":1920,\"height\":1080}],"
              "\"logical\":{\"width\":1080,\"height\":1920,\"scale\":1,\"transform\":\"90\"}}}";
    CHECK(tr_capture_list_displays(d, 4) == 1 && d[0].primary);
    CHECK(d[0].width == 1920 && d[0].height == 1080);
    CHECK(d[0].logical_width == 1080 && d[0].logical_height == 1920);
    outputs = "{\"off\":{\"name\":\"off\",\"current_mode\":null,\"logical\":null},"
              "\"bad\":{\"name\":\"bad\",\"current_mode\":5,\"modes\":[],\"logical\":{}}}";
    CHECK(tr_capture_list_displays(d, 4) == 0);
    outputs = "[]";
    CHECK(tr_capture_list_displays(d, 4) < 0);
    outputs = NULL;
    CHECK(tr_capture_list_displays(d, 4) < 0);
    return 0;
}
