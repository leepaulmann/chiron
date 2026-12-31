// The one real window: an SDL window showing the game's main framebuffer,
// scaled to whatever size the player gives it. Unless CHIRON_TEXT_HIRES=0, the
// strings gdi32_hires.c can vouch for are painted out of the frame before it
// is scaled and drawn again over it at the window's resolution, whenever the
// window shows the frame larger than its own size (at its own size the game's
// pixels are already exact, and redrawn text would only look different).
//
// Debugging aids for what only the scaled picture shows: CHIRON_OUTPUT_SNAPSHOT
// =file.bmp keeps that file showing the latest output as composited (at most
// four writes a second), and CHIRON_OUTPUT_SIZE=WxH composites into an
// off-screen picture of that size instead of the window's, so that a run can
// be judged as on a screen of that size (the window then shows it shrunk).
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gdi.h"
#include "gdi32_terrain.h"
#include "resample.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int tex_w, tex_h;

// How the frame is stretched to the window, from CHIRON_SCALE:
//   sharp: blown up by the largest whole number that fits, with
//     hard pixel edges, then smoothly stretched the rest of the way. Pixels
//     stay crisp without some rows and columns coming out wider than others.
//   crisp (default): blown up with hard edges by the smallest whole number
//     that reaches the window, then smoothly shrunk to fit. Shrinking a little blurs much
//     less than stretching, so edges stay crisper than sharp's at fractional
//     scales (a 1024x768 frame on a 2160-line screen: 3x and shrunk by 0.94,
//     rather than 2x and stretched by 1.41).
//   nearest: hard edges all the way (uneven pixel sizes at fractional scales).
//   smooth: one smooth stretch (soft at large scales).
//   lanczos: a Lanczos-3 filter with a little sharpening (resample.c, on the CPU), which smooths the steps between
//     the game's pixels without going soft. CHIRON_SHARPEN sets the sharpening (0 none to 2, default 0.5).
enum { SCALE_SHARP, SCALE_CRISP, SCALE_NEAREST, SCALE_SMOOTH, SCALE_LANCZOS };
static int scale_mode = SCALE_CRISP;
static SDL_Texture *scaled;  // sharp and crisp: the frame at a whole-number scale
static int scaled_k;
static SDL_Texture *overlay;  // the high-resolution text, one texel per output pixel
static int overlay_w, overlay_h;
static uint32_t *frame;  // the frame with that text painted out
static int frame_size;
static SDL_Texture *big;  // lanczos: the frame filtered to its size in the window
static uint32_t *big_pixels;
static int big_w, big_h;
static double sharpen = 0.5;
static SDL_Texture *offscreen;  // CHIRON_OUTPUT_SIZE
static int forced_w, forced_h;
static Uint32 wake_event;
static uint32_t *hi_frame;  // CHIRON_TERRAIN_HIRES: the frame at N times its size
static size_t hi_size;
static int logical_w, logical_h;

void sdl_host_init(void) {
    static int done;
    if (done) return;
    done = 1;
    const char *mode = getenv("CHIRON_SCALE");
    if (mode && !strcmp(mode, "nearest")) scale_mode = SCALE_NEAREST;
    else if (mode && !strcmp(mode, "sharp")) scale_mode = SCALE_SHARP;
    else if (mode && !strcmp(mode, "smooth")) scale_mode = SCALE_SMOOTH;
    else if (mode && !strcmp(mode, "lanczos")) scale_mode = SCALE_LANCZOS;
    else if (mode && *mode && strcmp(mode, "crisp"))
        fprintf(stderr, "chiron: CHIRON_SCALE=%s: expected crisp, sharp, nearest, smooth or lanczos; using crisp\n",
                mode);
    const char *amount = getenv("CHIRON_SHARPEN");
    if (amount && *amount) sharpen = atof(amount) < 0 ? 0 : atof(amount) > 2 ? 2 : atof(amount);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");  // let SIGINT/SIGTERM end the process
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "chiron: SDL_Init: %s\n", SDL_GetError());
        exit(1);
    }
    wake_event = SDL_RegisterEvents(1);
    SDL_StartTextInput();
}

void sdl_host_wake(void) {
    if (!wake_event) return;
    SDL_Event e = {.type = wake_event};
    SDL_PushEvent(&e);
}

// CHIRON_SNAPSHOT=file.bmp keeps the file showing the latest presented
// frame, for debugging without a person watching. Writes are limited to four
// a second; a frame that arrives sooner is kept and written later by
// sdl_host_snapshot_tick, so the file never stays behind the screen.
static const char *snapshot;
static SDL_Surface *snap;
static int snap_pending;
static Uint32 last_snapshot;

static int keep_frames = -1;

static const char *output_snapshot;
static SDL_Surface *out_snap;
static int out_pending;
static Uint32 last_out_snapshot;
static const struct surface *last_fb;

static void snapshot_frame(const struct surface *fb) {
    if (!snapshot) snapshot = getenv("CHIRON_SNAPSHOT") ? getenv("CHIRON_SNAPSHOT") : "";
    // A script's "snap" steps save the frame on screen, so it is kept too.
    if (keep_frames < 0) keep_frames = *snapshot || (getenv("CHIRON_SCRIPT") && strstr(getenv("CHIRON_SCRIPT"), "snap"));
    if (!keep_frames) return;
    if (!snap || snap->w != fb->width || snap->h != fb->height) {
        SDL_FreeSurface(snap);
        snap = SDL_CreateRGBSurfaceWithFormat(0, fb->width, fb->height, 32, SDL_PIXELFORMAT_XRGB8888);
    }
    for (int y = 0; y < fb->height; y++)
        memcpy((Uint8 *)snap->pixels + y * snap->pitch, fb->bits + y * fb->stride, fb->width * 4);
    if (*snapshot) {
        snap_pending = 1;
        sdl_host_snapshot_tick();
    }
}

// Save the frame on screen now (a script's "snap FILE" step).
void sdl_host_save_frame(const char *path) {
    if (!snap || SDL_SaveBMP(snap, path)) fprintf(stderr, "chiron: snap %s: no frame\n", path);
    // With CHIRON_OUTPUT_SNAPSHOT, the composited picture goes beside it, as NAME.out.bmp.
    if (output_snapshot && *output_snapshot && out_snap) {
        char out[600];
        size_t n = strlen(path);
        if (n > 4 && !strcmp(path + n - 4, ".bmp")) n -= 4;
        snprintf(out, sizeof(out), "%.*s.out.bmp", (int)n, path);
        SDL_SaveBMP(out_snap, out);
        fprintf(stderr, "chiron: hires at %s\n", out);
        if (last_fb) hires_report(last_fb);
    }
}

static void output_tick(void) {
    if (!out_pending || (last_out_snapshot && SDL_GetTicks() - last_out_snapshot < 250)) return;
    last_out_snapshot = SDL_GetTicks();
    out_pending = 0;
    SDL_SaveBMP(out_snap, output_snapshot);
    if (last_fb) hires_report(last_fb);
}

// Read back what has just been drawn, before it is presented.
static void read_output(int ow, int oh) {
    if (!out_snap || out_snap->w != ow || out_snap->h != oh) {
        SDL_FreeSurface(out_snap);
        out_snap = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_XRGB8888);
    }
    if (!offscreen) {
        SDL_RenderSetLogicalSize(renderer, 0, 0);  // so that the whole output is read, borders and all
        SDL_RenderSetViewport(renderer, NULL);
    }
    if (out_snap && !SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_XRGB8888, out_snap->pixels, out_snap->pitch))
        out_pending = 1;
    if (!offscreen) SDL_RenderSetLogicalSize(renderer, logical_w, logical_h);
    output_tick();
}

void sdl_host_snapshot_tick(void) {
    output_tick();
    if (!snap_pending || (last_snapshot && SDL_GetTicks() - last_snapshot < 250)) return;
    last_snapshot = SDL_GetTicks();
    snap_pending = 0;
    SDL_SaveBMP(snap, snapshot);
}

// For sharp scaling, draw the frame into `scaled` at the largest whole-number
// scale that fits the window's real pixels (which differ from its size on a
// high-DPI screen), with hard edges; the caller then stretches `scaled` the
// rest of the way smoothly. Crisp scaling takes the smallest whole number that
// reaches the window instead, and the caller shrinks `scaled` to fit. Returns
// 0 to draw the frame directly instead: at 1x, or if the renderer has no
// target textures.
static int sharp_scale(int ow, int oh) {
    if (scale_mode != SCALE_SHARP && scale_mode != SCALE_CRISP) return 0;
    int k = ow / tex_w < oh / tex_h ? ow / tex_w : oh / tex_h;
    // The fitting scale, rounded up unless the frame already fills the window
    // at a whole number.
    if (scale_mode == SCALE_CRISP && (k * tex_w < ow && k * tex_h < oh)) k++;
    if (k <= 1) {
        // No whole-number step fits; just stretch smoothly.
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);
        return 0;
    }
    if (!scaled || scaled_k != k) {
        if (scaled) SDL_DestroyTexture(scaled);
        scaled = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, tex_w * k,
                                   tex_h * k);
        scaled_k = k;
        if (!scaled) {
            scale_mode = SCALE_NEAREST;  // stay with the plain copy from now on
            SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
            return 0;
        }
        SDL_SetTextureScaleMode(scaled, SDL_ScaleModeLinear);
    }
    SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
    SDL_SetRenderTarget(renderer, scaled);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_SetRenderTarget(renderer, offscreen);
    return 1;
}

// For lanczos scaling, filter the frame to the w x h pixels it fills in the window and bring `big` up to date where
// it changed. Returns 0 to draw the frame the usual way instead (no texture).
static int lanczos_scale(const uint32_t *pixels, int pw, int ph, int stride, int w, int h) {
    if (!big || big_w != w || big_h != h) {
        if (big) SDL_DestroyTexture(big);
        big = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        free(big_pixels);
        big_pixels = big ? malloc((size_t)w * h * 4) : NULL;
        if (!big_pixels && big) SDL_DestroyTexture(big), big = NULL;
        big_w = w, big_h = h;
        if (big) SDL_SetTextureScaleMode(big, SDL_ScaleModeNearest);
    }
    if (!big) return 0;
    struct resample_rect r;
    resample_frame(pixels, pw, ph, stride, big_pixels, w, h, sharpen, &r);
    if (r.w > 0 && r.h > 0) {
        SDL_Rect sr = {r.x, r.y, r.w, r.h};
        SDL_UpdateTexture(big, &sr, big_pixels + (size_t)r.y * w + r.x, w * 4);
    }
    return 1;
}

// ---- The window's size, place and fullscreen, kept from run to run ----------

static const char *window_file;
static int want_fullscreen = -1;
// The window as it was last seen outside fullscreen and not maximised; w is 0 if it hasn't been. `game_w` and
// `game_h` are the game's screen it was sized for.
static struct {
    int game_w, game_h, w, h, placed, x, y, maximized, fullscreen;
} left;
static Uint32 fullscreen_check;  // when to see that a fullscreen start took, 0 if not to
static Uint32 window_changed;  // when it last changed, 0 if that is written

void sdl_host_window_options(int fullscreen, const char *file) {
    static char kept[4096];
    want_fullscreen = fullscreen;
    if (file) snprintf(kept, sizeof(kept), "%s", file), window_file = kept;
}

// Wayland neither tells a window its place nor lets it choose one, and tiling compositors there call every window
// maximised, floating ones too, so neither is kept on Wayland.
static int window_has_place(void) {
    const char *driver = SDL_GetCurrentVideoDriver();
    return driver && strcmp(driver, "wayland") != 0;
}

static int on_a_display(int x, int y) {
    SDL_Point p = {x, y};
    SDL_Rect r;
    for (int i = 0; i < SDL_GetNumVideoDisplays(); i++)
        if (!SDL_GetDisplayBounds(i, &r) && SDL_PointInRect(&p, &r)) return 1;
    return 0;
}

static SDL_Window *open_window(const char *title, int w, int h) {
    int x = SDL_WINDOWPOS_CENTERED, y = SDL_WINDOWPOS_CENTERED;
    Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    int game_w = w, game_h = h, fullscreen = 0;
    FILE *f = window_file ? fopen(window_file, "r") : NULL;
    if (f) {
        int n = fscanf(f, "%d %d %d %d %d %d %d %d %d", &left.game_w, &left.game_h, &left.w, &left.h, &left.placed,
                       &left.x, &left.y, &left.maximized, &left.fullscreen);
        fclose(f);
        if (n == 9) fullscreen = left.fullscreen;
        // A size chosen for another game screen says nothing about this one.
        if (n == 9 && left.game_w == w && left.game_h == h && left.w >= 160 && left.h >= 120 && left.w <= 16384 &&
            left.h <= 16384) {
            w = left.w, h = left.h;
            if (left.placed && window_has_place() && on_a_display(left.x + w / 2, left.y + h / 2))
                x = left.x, y = left.y;
            if (left.maximized && window_has_place()) flags |= SDL_WINDOW_MAXIMIZED;
        } else {
            memset(&left, 0, sizeof(left));
        }
    }
    left.game_w = game_w, left.game_h = game_h;
    if (want_fullscreen >= 0) fullscreen = want_fullscreen;
    if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP, fullscreen_check = (SDL_GetTicks() + 500) | 1;
    return SDL_CreateWindow(title, x, y, w, h, flags);
}

void sdl_host_window_event(int event) {
    if (event == SDL_WINDOWEVENT_SIZE_CHANGED || event == SDL_WINDOWEVENT_MOVED ||
        event == SDL_WINDOWEVENT_MAXIMIZED || event == SDL_WINDOWEVENT_RESTORED)
        window_changed = SDL_GetTicks() | 1;
}

void sdl_host_window_save(void) {
    if (!window_changed || !window) return;
    window_changed = 0;
    if (!window_file) return;
    Uint32 flags = SDL_GetWindowFlags(window);
    left.fullscreen = (flags & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
    if (!left.fullscreen) {
        left.maximized = window_has_place() && (flags & SDL_WINDOW_MAXIMIZED);
        if (!left.maximized) {
            SDL_GetWindowSize(window, &left.w, &left.h);
            left.placed = window_has_place();
            if (left.placed) SDL_GetWindowPosition(window, &left.x, &left.y);
        }
    }
    char tmp[4200];
    snprintf(tmp, sizeof(tmp), "%s.new", window_file);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d %d %d\n", left.game_w, left.game_h, left.w, left.h, left.placed, left.x, left.y,
            left.maximized, left.fullscreen);
    if (fclose(f) || rename(tmp, window_file)) remove(tmp);
}

// Moving and resizing send a stream of events, so the file waits until a second after the last one.
void sdl_host_window_tick(void) {
    // Hyprland can pass over a request made before the window is on screen; ask once more then.
    if (fullscreen_check && window && SDL_TICKS_PASSED(SDL_GetTicks(), fullscreen_check)) {
        fullscreen_check = 0;
        if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN))
            SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    if (window_changed && SDL_TICKS_PASSED(SDL_GetTicks(), window_changed + 1000)) sdl_host_window_save();
}

void sdl_host_toggle_fullscreen(void) {
    if (!window) return;
    fullscreen_check = 0;
    int on = !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0))
        fprintf(stderr, "chiron: fullscreen: %s\n", SDL_GetError());
    window_changed = SDL_GetTicks() | 1;
}

void sdl_host_clamp_mouse(int *x, int *y) {
    if (!window || !logical_w || !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    *x = *x < 0 ? 0 : *x >= logical_w ? logical_w - 1 : *x;
    *y = *y < 0 ? 0 : *y >= logical_h ? logical_h - 1 : *y;
}

void sdl_host_present(struct surface *fb, const char *title) {
    sdl_host_init();
    if (!window) {
        window = open_window(title, fb->width, fb->height);
        if (!window) {
            fprintf(stderr, "chiron: SDL_CreateWindow: %s\n", SDL_GetError());
            exit(1);
        }
        // No vsync: presenting happens on the game's thread, and a hidden or
        // occluded window can make a vsynced present block for a long time,
        // slowing the whole game. user32 already limits presents to the
        // display rate.
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
        if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (logical_w != fb->width || logical_h != fb->height) {
        // Letterbox and scale; SDL also maps mouse events back to these
        // logical coordinates.
        SDL_RenderSetLogicalSize(renderer, fb->width, fb->height);
        logical_w = fb->width, logical_h = fb->height;
    }
    snapshot_frame(fb);
    last_fb = fb;

    if (!output_snapshot) {
        output_snapshot = getenv("CHIRON_OUTPUT_SNAPSHOT") ? getenv("CHIRON_OUTPUT_SNAPSHOT") : "";
        const char *size = getenv("CHIRON_OUTPUT_SIZE");
        if (size && sscanf(size, "%dx%d", &forced_w, &forced_h) != 2) forced_w = forced_h = 0;
    }
    int ow = forced_w, oh = forced_h;
    if (ow > 0 && oh > 0) {
        if (!offscreen)
            offscreen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, ow, oh);
    } else if (SDL_GetRendererOutputSize(renderer, &ow, &oh)) {
        ow = fb->width, oh = fb->height;
    }

    // The part of the output the frame fills, which is the size the text is drawn for.
    double scale = (double)ow / fb->width < (double)oh / fb->height ? (double)ow / fb->width : (double)oh / fb->height;
    int w = (int)(fb->width * scale + 0.5), h = (int)(fb->height * scale + 0.5);
    int strings = 0;
    if (hires_on() && fb->bpp == 32 && scale > 1.0) {
        if (frame_size != fb->width * fb->height) {
            frame_size = fb->width * fb->height;
            frame = realloc(frame, (size_t)frame_size * 4);
        }
        uint32_t *text = NULL;
        RECT dirty;
        strings = hires_compose(fb, frame, w, h, &text, &dirty);
        if (!overlay || overlay_w != w || overlay_h != h) {
            if (overlay) SDL_DestroyTexture(overlay);
            overlay = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
            overlay_w = w, overlay_h = h;
            if (overlay) SDL_SetTextureBlendMode(overlay, SDL_BLENDMODE_BLEND);
            if (overlay && text) SDL_UpdateTexture(overlay, NULL, text, w * 4);
        } else if (text && dirty.right > dirty.left && dirty.bottom > dirty.top) {
            SDL_Rect r = {dirty.left, dirty.top, dirty.right - dirty.left, dirty.bottom - dirty.top};
            SDL_UpdateTexture(overlay, &r, text + r.y * w + r.x, w * 4);
        }
        if (!overlay) strings = 0;
    }
    const uint32_t *pixels = strings ? frame : (const uint32_t *)fb->bits;
    int stride = strings ? fb->width * 4 : fb->stride;
    // The terrain layer gives the frame at N times its size, its terrain drawn at that size.
    int pw = fb->width, ph = fb->height, n = terrain_hires_scale();
    if (n && fb->bpp == 32 && scale > 1.0) {
        size_t need = (size_t)fb->width * n * fb->height * n;
        if (need > hi_size) {
            free(hi_frame);
            hi_frame = malloc(need * 4);
            hi_size = hi_frame ? need : 0;
        }
        if (hi_frame && terrain_compose(fb, pixels, stride, hi_frame, scale_mode == SCALE_LANCZOS || scale_mode == SCALE_SMOOTH))
            pixels = hi_frame, pw *= n, ph *= n, stride = pw * 4;
    }
    if (!texture || tex_w != pw || tex_h != ph) {
        if (texture) SDL_DestroyTexture(texture);
        if (scaled) SDL_DestroyTexture(scaled);
        scaled = NULL;
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, pw, ph);
        tex_w = pw, tex_h = ph;
        // Lanczos scaling leaves a window smaller than the frame to the plain smooth shrink.
        SDL_SetTextureScaleMode(texture, scale_mode == SCALE_SMOOTH || scale_mode == SCALE_LANCZOS
                                             ? SDL_ScaleModeLinear
                                             : SDL_ScaleModeNearest);
    }
    int filtered = scale_mode == SCALE_LANCZOS && fb->bpp == 32 && scale > 1.0 &&
                   lanczos_scale(pixels, pw, ph, stride, w, h);
    if (!filtered) SDL_UpdateTexture(texture, NULL, pixels, stride);

    // Into the window the logical size places the frame; an off-screen picture has none, so say where.
    SDL_Rect place = {(ow - w) / 2, (oh - h) / 2, w, h};
    const SDL_Rect *to = offscreen ? &place : NULL;
    if (offscreen) SDL_SetRenderTarget(renderer, offscreen);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, filtered ? big : sharp_scale(ow, oh) ? scaled : texture, NULL, to);
    if (strings) SDL_RenderCopy(renderer, overlay, NULL, to);
    if (*output_snapshot) read_output(ow, oh);
    if (offscreen) {
        SDL_SetRenderTarget(renderer, NULL);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, offscreen, NULL, NULL);
    }
    SDL_RenderPresent(renderer);
}

void sdl_host_warp_mouse(int x, int y) {
    if (!window) return;
    int wx, wy;
    SDL_RenderLogicalToWindow(renderer, x, y, &wx, &wy);
    SDL_WarpMouseInWindow(window, wx, wy);
}

void sdl_host_set_cursor(void *sdl_cursor, int visible) {
    if (sdl_cursor) SDL_SetCursor(sdl_cursor);
    SDL_ShowCursor(visible && sdl_cursor ? SDL_ENABLE : SDL_DISABLE);
}
