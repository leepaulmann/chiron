// The player's settings in chiron.conf, besides the game folder.
#pragma once

struct settings {
    int screen_w, screen_h;  // 0 if not set
    int volume;              // -1 if not set
    int fullscreen;          // -1 if not set: as the window was left
};

// Read the settings. The picture's (scale, sharpen, text_hires, text_aa,
// terrain_hires) are handed on as the CHIRON_* environment variables that the
// display code reads, unless the variable is already set, so a variable given
// for one run wins. Call before anything reads them and before other threads
// start. A value that makes no sense is reported and left out.
void settings_load(struct settings *s);

// Parse "WIDTHxHEIGHT". Returns 1 if both are sizes the game can take.
int settings_parse_size(const char *v, int *w, int *h);

// Whether this run is driven by a script, a soak or snapcheck. Such runs must
// not depend on the player's settings, nor change them.
int settings_unattended(void);
