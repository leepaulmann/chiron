#include "settings.h"

#include "install.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

int settings_unattended(void) {
    return getenv("CHIRON_SCRIPT") || getenv("CHIRON_SOAK") || getenv("CHIRON_MUTE") || getenv("CHIRON_FIXED_TIME");
}

int settings_parse_size(const char *v, int *w, int *h) {
    int a, b, used = 0;
    if (sscanf(v, "%dx%d%n", &a, &b, &used) != 2 || v[used]) return 0;
    if (a < 640 || b < 480 || a > 16384 || b > 16384) return 0;
    *w = a, *h = b;
    return 1;
}

static int get(const char *key, char *out, size_t outlen) {
    if (!install_config_get(key, out, outlen)) return 0;
    size_t n = strlen(out);
    while (n && (out[n - 1] == ' ' || out[n - 1] == '\t')) out[--n] = 0;
    return n > 0;
}

static void complain(const char *key, const char *value, const char *expected) {
    fprintf(stderr, "chiron: chiron.conf: %s = %s: expected %s; ignored\n", key, value, expected);
}

// yes/no, on/off, true/false or 1/0; -1 for anything else.
static int parse_bool(const char *v) {
    static const char *const yes[] = {"yes", "on", "true", "1"}, *const no[] = {"no", "off", "false", "0"};
    for (int i = 0; i < 4; i++) {
        if (!strcasecmp(v, yes[i])) return 1;
        if (!strcasecmp(v, no[i])) return 0;
    }
    return -1;
}

static int parse_int(const char *v, int lo, int hi, int *out) {
    char *end;
    long n = strtol(v, &end, 10);
    if (end == v || *end || n < lo || n > hi) return 0;
    *out = (int)n;
    return 1;
}

static void bool_to_env(const char *key, const char *var) {
    char v[64];
    if (!get(key, v, sizeof(v))) return;
    int b = parse_bool(v);
    if (b < 0) complain(key, v, "yes or no");
    else setenv(var, b ? "1" : "0", 0);
}

void settings_load(struct settings *s) {
    char v[64];
    *s = (struct settings){.volume = -1, .fullscreen = -1};
    if (settings_unattended()) return;

    if (get("screen", v, sizeof(v)) && !settings_parse_size(v, &s->screen_w, &s->screen_h))
        complain("screen", v, "a size such as 1024x768");
    if (get("volume", v, sizeof(v)) && !parse_int(v, 0, 100, &s->volume)) complain("volume", v, "0 to 100");
    if (get("fullscreen", v, sizeof(v)) && (s->fullscreen = parse_bool(v)) < 0) complain("fullscreen", v, "yes or no");

    if (get("scale", v, sizeof(v))) {
        static const char *const modes[] = {"crisp", "sharp", "nearest", "smooth", "lanczos"};
        int ok = 0;
        for (int i = 0; i < 5; i++) ok |= !strcmp(v, modes[i]);
        if (ok) setenv("CHIRON_SCALE", v, 0);
        else complain("scale", v, "crisp, sharp, nearest, smooth or lanczos");
    }
    if (get("sharpen", v, sizeof(v))) {
        char *end;
        double d = strtod(v, &end);
        if (end == v || *end || !isfinite(d) || d < 0 || d > 2) complain("sharpen", v, "0 to 2");
        else setenv("CHIRON_SHARPEN", v, 0);
    }
    bool_to_env("text_hires", "CHIRON_TEXT_HIRES");
    bool_to_env("text_aa", "CHIRON_TEXT_AA");
    if (get("terrain_hires", v, sizeof(v))) {
        int n;
        if (parse_int(v, 2, 4, &n)) setenv("CHIRON_TERRAIN_HIRES", v, 0);
        else if ((n = parse_bool(v)) >= 0) setenv("CHIRON_TERRAIN_HIRES", n ? "2" : "0", 0);
        else complain("terrain_hires", v, "no, 2, 3 or 4");
    }
}
