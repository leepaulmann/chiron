// chiron.conf's settings: what each value becomes, bad values, the
// environment's precedence, and unattended runs, which take none of them.
#include "install.h"
#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(c) \
    do { \
        if (!(c)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), failures++; \
    } while (0)

static char dir[] = "/tmp/chiron_settings_XXXXXX", conf[256];
static const char *const vars[] = {"CHIRON_SCALE", "CHIRON_SHARPEN", "CHIRON_TEXT_HIRES", "CHIRON_TEXT_AA",
                                   "CHIRON_TERRAIN_HIRES"};

static struct settings load(const char *text) {
    for (int i = 0; i < 5; i++) unsetenv(vars[i]);
    FILE *f = fopen(conf, "w");
    fputs(text, f);
    fclose(f);
    struct settings s;
    settings_load(&s);
    return s;
}

static int is(const char *var, const char *want) {
    const char *v = getenv(var);
    return want ? v && !strcmp(v, want) : !v;
}

int main(void) {
    char sub[128];
    if (!mkdtemp(dir)) return 1;
    unsetenv("CHIRON_SCRIPT"), unsetenv("CHIRON_SOAK"), unsetenv("CHIRON_MUTE"), unsetenv("CHIRON_FIXED_TIME");
    setenv("XDG_CONFIG_HOME", dir, 1);
    CHECK(install_config_set("game", "/games/smac") == 0);  // makes the folder
    snprintf(sub, sizeof(sub), "%s/chiron", dir);
    snprintf(conf, sizeof(conf), "%s/chiron.conf", sub);

    struct settings s = load("# nothing\n#volume = 3\n");
    CHECK(!s.screen_w && !s.screen_h && s.volume == -1 && s.fullscreen == -1);
    for (int i = 0; i < 5; i++) CHECK(is(vars[i], NULL));

    s = load("screen = 1280x960 \nvolume=40\nfullscreen = Yes\nscale = lanczos\nsharpen = 0.8\n"
             "text_hires = off\ntext_aa = on\nterrain_hires = 3\n");
    CHECK(s.screen_w == 1280 && s.screen_h == 960 && s.volume == 40 && s.fullscreen == 1);
    CHECK(is("CHIRON_SCALE", "lanczos") && is("CHIRON_SHARPEN", "0.8") && is("CHIRON_TEXT_HIRES", "0"));
    CHECK(is("CHIRON_TEXT_AA", "1") && is("CHIRON_TERRAIN_HIRES", "3"));

    load("terrain_hires = no\n");
    CHECK(is("CHIRON_TERRAIN_HIRES", "0"));
    load("terrain_hires = yes\n");
    CHECK(is("CHIRON_TERRAIN_HIRES", "2"));

    // Bad values are left out.
    s = load("screen = 1280\nvolume = 101\nfullscreen = maybe\nscale = big\nsharpen = nan\ntext_hires = 2\n"
             "terrain_hires = 9\n");
    CHECK(!s.screen_w && s.volume == -1 && s.fullscreen == -1);
    for (int i = 0; i < 5; i++) CHECK(is(vars[i], NULL));

    // A variable given for the run wins.
    load("scale = smooth\n");
    setenv("CHIRON_SCALE", "nearest", 1);
    settings_load(&s);
    CHECK(is("CHIRON_SCALE", "nearest"));

    setenv("CHIRON_SCRIPT", "1 close", 1);
    s = load("screen = 1280x960\nvolume = 1\nfullscreen = yes\nscale = smooth\n");
    CHECK(!s.screen_w && s.volume == -1 && s.fullscreen == -1 && is("CHIRON_SCALE", NULL));

    int w = 7, h = 7;
    CHECK(settings_parse_size("800x600", &w, &h) && w == 800 && h == 600);
    CHECK(!settings_parse_size("800x600x", &w, &h) && !settings_parse_size("1x1", &w, &h) && w == 800);

    unlink(conf), rmdir(sub), rmdir(dir);
    if (!failures) puts("ok");
    return failures != 0;
}
