// The battle report and odds window, the game's BattleWin: one global object (0x6eeed8) built by a static
// initializer and destroyed by an atexit handler. It is not a GraphicWin: its first dword is a vtable (0x66aa44
// once built, 0x66a6e4 while the constructor runs), and then comes a Time object (0x8) that the window pulses every
// five seconds to hand the screen back, four boxes (0x30 to 0x6f) it draws its frame in, and two copies of the main
// screen's panel rectangles (0x70, 0x90).
//
// Rebuilt as one class (see "Rebuilding a screen" in CLAUDE.md): CHIRON_SKIP=battlewin gives the functions back.
// Written here: the life cycle (static initializer, constructor, destructor, atexit handler), init, the timer's
// pulse, stop and the two callbacks the pulse calls, clear, on_status, the interface handlers, and battle_report
// (0x421b50, called by the status panel's battle entry while the window's mode is on top).
//
// A function is hooked once a planted wrong value in it changed a snap of battlewin.scene, battlewin_iface.scene or
// battlewin_report.scene: on_status (the slide left up on closing: pixels at "closed"), on_iface_left_down (the turn
// ended whatever the spot list answers: pixels from "down-nothing") and the six no-op handlers (one function: a word of
// the object counted up, bw_obj at "noops"), besides the earlier ones (constructor, init, clear, pulse and stop).
// battle_report's branches each changed a snap of battlewin_report.scene when planted: the noun after the name in
// another language ("language"), a faction's own unit without its adjective ("player"), the debug view's number
// ("debug"), the three dead labels ("dead", "dead-artifact"), two probe teams without the weapon line ("probes"), the
// weapon line left undrawn with negative odds ("negative"), the zero before hundredths under ten ("hundredths"), the
// modifiers' labels and the morale's plus sign ("modifiers"), the defender's weapon with flags 2 ("flags2") and a ship's
// armour even then ("ship"), psi from a faction's psi weapon ("psi-weapon"), the triad's psi strengths ("native",
// "psi-armour"), the native pictures ("isle-locusts", "sealurk-spore", "tower-worm") and the 800x600 layout ("narrow").
// Written but NOT hooked:
// - the timer's callback (both entries), on_iface_button_clicked and on_iface_group_clicked: each first hands the
//   main interface's sub interface back (release_iface_mode), but in the scenes the battle window's mode is never on
//   the stack when they run (set_iface_mode does not push mode 10 over another mode), so the release does nothing,
//   and a plant that left it out (or passed the button's id plus one) changed no snap, even with the stack's top and
//   owner words in the state and the report opened again just before;
// - the destructor and the atexit handler, which run as the game exits, after a scene's last snap.
//
// The object keeps the original's layout. The Buffer that init builds and closes on its own stack is never
// used; it is still built and closed, since both are calls with effects.
//
// battle_report leaves the main Buffer's fonts pointing at its own three Font objects, gone once it returns, as the
// original does; the colour its braces take is whatever the Buffer's second colour was (the info panel sets it). The
// union of the two lower boxes it makes with user32's UnionRect is never used; the call is still made.
//
// Differences from the original that can't be seen: the exception frames are not reproduced.
// Differences from OpenSMACX/Thinker: Thinker names the static initializer "atexit_dtor" and the atexit handler
// "dynamic_init"; the names here follow what the code does.
#include "battlewin.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../engine/bufobj.h"
#include "../engine/font.h"
#include "../engine/game.h"
#include "../engine/sprite.h"
#include "../engine/strlist.h"
#include "../engine/text.h"
#include "../engine/veh.h"
#include "../engine/win.h"

enum { VTABLE_BASE = 0x66a6e4, VTABLE = 0x66aa44 };

struct game_battlewin {
    void *vtable;            // 0x0
    int32_t iface_id;        // 0x4: the sub interface's id, 10
    struct game_time timer;  // 0x8
    struct ui_rect box[4];   // 0x30: first half of b, second half of b, first half of a, second half of a
    struct ui_rect panel_a;  // 0x70: a copy of the main screen's panel rectangle at 0x7af5a0
    GAME_PAD(0x80, 0x90);
    struct ui_rect panel_b;  // 0x90: a copy of the one at 0x7af5e0
};
GAME_AT(struct game_battlewin, iface_id, 0x4);
GAME_AT(struct game_battlewin, timer, 0x8);
GAME_AT(struct game_battlewin, box, 0x30);
GAME_AT(struct game_battlewin, panel_a, 0x70);
GAME_AT(struct game_battlewin, panel_b, 0x90);
_Static_assert(sizeof(struct game_battlewin) == 0xa0, "size of BattleWin as far as it is used here");

enum {
    PANEL_A = 0x7af5a0,
    PANEL_B = 0x7af5e0,
    PANEL_WORD = 0x7af5b0,  // a word of the panel table, read as the clip's width
    MAIN_BUFFER = 0x7aec64,
    MAIN_BUFFER_FIELD = 0x7aece8,
    FRAME_BOX = 0x78d528,
    CURRENT_BATTLE_WIN = 0x7ae818,  // the global that init sets to the window
    SPOT_LIST = 0x7d3854,
    BASE_INFC = 0x7af234,
    // The four windows the report covers, shown by on_status(0) and hidden by on_status(1).
    WIN_A = 0x7b1804,
    WIN_B = 0x7b2350,
    WIN_C = 0x7b39e8,
    WIN_D = 0x7b4534,
};

// ---- Pure part ---------------------------------------------------------------------------------------------

int battlewin_half(int w) {
    int v = w + 3;
    return (v - (v >> 31)) >> 1;  // cdq; sub eax, edx; sar eax, 1: rounds toward zero
}

void battlewin_boxes_make(const struct ui_rect *a, const struct ui_rect *b, struct battlewin_boxes *out) {
    int l = b->left + 4, t = b->top + 4, r = b->right - 4, bt = b->bottom - 4;
    int mid = battlewin_half(r - l) + l - 3;
    out->first_half_b = (struct ui_rect){l, t, mid, bt};
    int d = mid - l + 3;
    out->second_half_b = (struct ui_rect){l + d, t, mid + d, bt};
    l = a->left + 4;
    t = a->top + 4;
    r = a->right - 4;
    bt = a->bottom - 4;
    mid = battlewin_half(r - l) + l - 3;
    out->first_half_a = (struct ui_rect){l, t, mid, bt};
    out->second_half_a = (struct ui_rect){mid + 3, t, a->right - 4, bt};
}

static void *obj(uint32_t addr) { return game_at(addr); }

// ---- The battle report: the pure part --------------------------------------------------------------------------

// The game's clamp (0x422f00): the low bound wins when the bounds cross.
static int clamp(int v, int lo, int hi) {
    if (v < lo || hi < lo) return lo;
    return v > hi ? hi : v;
}

int battlewin_hp(int artifact, int reactor, int damage) {
    int full = artifact ? 1 : clamp(reactor, 1, 100) * 10;
    return clamp(full - damage, 0, 9999);
}

int battlewin_morale_pct(int morale) { return (morale - 2) * 100 / 8; }

int battlewin_odds_whole(int odds) { return odds >> 8; }

int battlewin_odds_hundredths(int odds) { return ((odds & 0xff) * 100) >> 8; }

uint32_t battlewin_native_sprite(int proto) {
    switch (proto) {
    case 9: return 0x76dc30;   // Isle of the Deep
    case 10: return 0x78a4a0;  // Locusts of Chiron
    case 14: return 0x779570;  // Sealurk
    case 15: return 0x7ac000;  // Spore Launcher
    case 19: return 0x787e70;  // Fungal Tower
    default: return 0x779200;  // Mind Worms
    }
}

// ---- Life cycle ----------------------------------------------------------------------------------------------

static void *UI_THIS battlewin_ctor(struct game_battlewin *bw) {
    bw->vtable = (void *)(uintptr_t)VTABLE_BASE;
    time_ctor(&bw->timer);
    bw->vtable = (void *)(uintptr_t)VTABLE;
    return bw;
}

static void UI_THIS battlewin_dtor(struct game_battlewin *bw) { time_dtor(&bw->timer); }

// The atexit handler (the original's is a jump to the destructor with the object in ecx).
static __attribute__((unused)) void UI_CDECL battlewin_atexit(void) { battlewin_dtor(game_battle_win); }

// The static initializer: builds the object, then registers the handler that destroys it at exit.
static void UI_CDECL battlewin_static_init(void) {
    battlewin_ctor(game_battle_win);
    game_crt_atexit((void (*)(void))game_at(0x4219d0));
}

// Lays the window out from the main screen's panels and makes itself the current battle window.
static void UI_THIS battlewin_init(struct game_battlewin *bw) {
    struct game_buffer scratch;
    buffer_ctor(&scratch);
    const struct ui_rect *a = obj(PANEL_A), *b = obj(PANEL_B);
    bw->panel_a = *a;
    bw->panel_b = *b;
    struct battlewin_boxes boxes;
    battlewin_boxes_make(a, b, &boxes);
    bw->box[0] = boxes.first_half_b;
    bw->box[1] = boxes.second_half_b;
    bw->box[2] = boxes.first_half_a;
    bw->box[3] = boxes.second_half_a;
    bw->iface_id = 10;
    *(struct game_battlewin **)game_at(CURRENT_BATTLE_WIN) = bw;
    buffer_dtor(&scratch);
}

// ---- The timer -----------------------------------------------------------------------------------------------

// What the timer calls (the daemon and its twin both: hand the screen back).
static __attribute__((unused)) void UI_CDECL battlewin_timer_callback(void) { game_release_iface_mode(game_battle_win); }

static void UI_THIS battlewin_pulse_timer(struct game_battlewin *bw) {
    time_pulse(&bw->timer, game_at(0x422ec0), NULL, 0x1388, 5);
}

static void UI_THIS battlewin_stop_timer(struct game_battlewin *bw) { time_stop(&bw->timer); }

// ---- Drawing and showing -------------------------------------------------------------------------------------

// Draws the frame in each of the four boxes and brings the interface up to date.
static void UI_THIS battlewin_clear(struct game_battlewin *bw) {
    struct game_buffer *buf = obj(MAIN_BUFFER);
    for (int i = 0; i < 4; i++) buffer_box_sprite(buf, (const int32_t *)&bw->box[i], obj(FRAME_BOX));
    game_main_interface_redraw_complete(game_main_interface);
    graphic_win_soft_update_2(game_main_interface);
}

// A window's own virtuals: slot 4 takes an argument, slot 8 none.
static void vslot4(uint32_t addr, int arg) { UI_VCALL(void(UI_THIS *)(void *, int), obj(addr), 4, arg); }
static void vslot8(uint32_t addr) { UI_VCALL(void(UI_THIS *)(void *), obj(addr), 8); }

// Opens (nonzero) or closes the report: the four windows over the map are told, and the slide and alert follow.
static void UI_THIS battlewin_on_status(struct game_battlewin *bw, int open) {
    (void)bw;
    if (open) {
        buffer_set_clip_2(obj(MAIN_BUFFER), 0, 0, *(int32_t *)game_at(PANEL_WORD), -*(int32_t *)game_at(MAIN_BUFFER_FIELD));
        game_main_interface_restore_back(game_main_interface, 0);
        vslot4(WIN_A, 0);
        vslot4(WIN_B, 0);
        vslot4(WIN_C, 0);
        vslot4(WIN_D, 0);
        game_slide_show(NULL, 2);
        game_main_interface_set_alert(game_main_interface, 1);
        game_main_interface_set_date(game_main_interface, 0);
        graphic_win_soft_update_2(game_main_interface);
        return;
    }
    vslot8(WIN_C);
    vslot8(WIN_D);
    vslot8(WIN_A);
    vslot8(WIN_B);
    game_main_interface_set_alert(game_main_interface, 0);
    game_slide_hide(NULL, 2);
}

// ---- The interface handlers ----------------------------------------------------------------------------------

static __attribute__((unused)) void UI_THIS battlewin_on_iface_button_clicked(struct game_battlewin *bw, int id) {
    game_release_iface_mode(bw);
    game_main_interface_on_iface_button_clicked(obj(BASE_INFC), id);
}

static __attribute__((unused)) void UI_THIS battlewin_on_iface_group_clicked(struct game_battlewin *bw, int group, int a, int b) {
    if (group != 1) return;
    game_release_iface_mode(bw);
    game_main_interface_on_iface_group_clicked(obj(BASE_INFC), 1, a, b);
}

static void UI_THIS battlewin_noop(struct game_battlewin *bw, int a, int b) { (void)bw, (void)a, (void)b; }

// A button going down: asks the spot list what is under the point; when that is found and the second argument
// (which the call is given the address of, and may overwrite) reads 5, the player's turn ends.
static void UI_THIS battlewin_on_iface_left_down(struct game_battlewin *bw, int x, int y) {
    (void)bw;
    int r = game_spot_check(obj(SPOT_LIST), x, y, &y, NULL);
    if (r != -1 && y == 5) game_console_end_my_turn(game_console);
}

// ---- The battle report ---------------------------------------------------------------------------------------

enum {
    IFACE_MODES = 0x7ae778,   // a word by the interface's mode
    IFACE_TOP = 0x7d392c,     // the mode on top
    SCREEN_W = 0x9b7b1c,
    FONT_FACE = 0x691b2c,     // char *: the face of the fonts
    TEXT_COLOR = 0x68a5a4,
    FACTION_COLOR = 0x68fa30, FACTION_SHADOW = 0x68fa50,  // a word per faction
    FACTION_LOGOS = 0x78edf0, // a sprite per faction, 0x65c bytes apart
    CURRENT_PLAYER = 0x939284,
    LANGUAGE = 0x9bc054,      // nonzero: not English (the faction's noun follows the design's name)
    PARSE_GENDER = 0x9bbfec, PARSE_PLURAL = 0x9bbff0,
    GAME_STATE = 0x9a64c0,    // 0x80: the debug view, which adds the unit's number
    PSI_OFFENSE = 0x94979c, PSI_DEFENSE = 0x9497a8,  // a word per triad
    ICON_SCALE = 0x691e6c, ICON_SCALE_DIV = 0x691e70,
    MAIN_RECT = 0x7aec94,     // the main Buffer's own rectangle
    MAIN_INTERFACE = 0x7ae820,
    UNION_RECT = 0x669328,    // the import of user32's UnionRect
    CURSOR_REFRESH = 0x5fca30,
};
enum { PLAN_PROBE = 11, PLAN_ARTIFACT = 12 };
// The strings the lines are put together from (the game's): the colon, the space, the brackets, the plus signs and
// per cents, the braces (the colour change buffer_wrap_3 reads) and the point and zero of the odds.
enum {
    S_COLON = 0x682e94, S_SPACE = 0x682820, S_OPEN = 0x682e9c, S_CLOSE = 0x682e98,
    S_PLUS_MORALE = 0x682ea4, S_PCT_MORALE = 0x682ea8, S_PLUS_MOD = 0x682eac, S_PCT_MOD = 0x682eb0,
    S_ODDS_OPEN = 0x682eb4, S_DOT = 0x682eb8, S_ZERO = 0x682ebc, S_ODDS_CLOSE = 0x682ec0,
    S_HP_OPEN = 0x682ec4, S_HP_CLOSE = 0x682ec8,
};
// Labels (byte offsets into the label table).
enum { L_PSI = 0x310, L_DEAD = 0x498, L_DEAD_NATIVE = 0x49c, L_DEAD_ARTIFACT = 0x4a0, L_ODDS = 0x520, L_HP = 0x1e4 };

static int32_t word(uint32_t addr) { return *(int32_t *)game_at(addr); }
static const char *text(uint32_t addr) { return game_at(addr); }
static const char *label(int byte_offset) { return game_label(byte_offset / 4); }
static void clear_text(void) { game_battle_text[0] = 0; }
static void cat(const char *s) { strcat(game_battle_text, s); }
static void cat_number(int v) {
    char n[34];
    sprintf(n, "%d", v);
    strcat(game_battle_text, n);
}
static void faction_color(struct game_buffer *buf, int f) {
    buffer_set_text_color(buf, word(FACTION_COLOR + 4 * (uint32_t)f), word(FACTION_SHADOW + 4 * (uint32_t)f), 1, 1);
}
static struct unit_proto *proto_of(int veh) { return &game_protos[game_vehs[veh].proto]; }
static int veh_hp(int veh) {
    const struct unit_proto *p = proto_of(veh);
    return battlewin_hp(p->plan == PLAN_ARTIFACT, p->reactor, game_vehs[veh].damage);
}

// A side's picture and name in its box: the faction's logo (or the native's own picture) centred across the box, as
// far down from the box's top as it is in from the sides (the original's arithmetic), and the faction's formal name
// wrapped and centred under it.
static void report_side(struct game_buffer *buf, int f, int proto, const struct ui_rect *box, int32_t *rect) {
    struct game_sprite *s = f ? obj(FACTION_LOGOS + 0x65c * (uint32_t)f) : obj(battlewin_native_sprite(proto));
    int x = (box->right - box->left - s->full_w) / 2 + box->left;
    int y = box->top - box->left + x;
    sprite_draw_2(s, buf, s->key, x, y, 1, 1);
    rect[0] = box->left + 3;
    rect[1] = s->full_h + y + 3;
    rect[2] = box->right - 3;
    rect[3] = box->bottom - 3;
    faction_color(buf, f);
    buffer_wrap_cent_6(buf, game_faction_defs[f].formal_name, rect);
}

// The report of a battle between units veh_a (the attacker) and veh_b on the status panel, while the battle window's
// mode (10) is on top: both sides' pictures and names in the lower boxes, then for each side in its upper box the
// unit's picture (wide screens), its name, stats, weapon or armour with its strength, morale, the modifiers the battle
// computed, the odds (in 1/256ths) and the hit points. Then the window's timer is started, which hands the screen back.
// Bit 1 of `flags` shows the defender's weapon instead of its armour, unless it is a ship. A psi battle (a psi weapon
// or armour, or a native attacker) shows the psi line and the triad's psi strength; two probe teams show neither. With
// negative odds the weapon line is put together but not drawn, as in the original.
static void UI_THIS battlewin_battle_report(struct game_battlewin *bw, int veh_a, int veh_b, int odds_a, int odds_b, int flags) {
    struct font plain, bold, italic;
    font_ctor(&plain);
    font_ctor(&bold);
    font_ctor(&italic);
    if (word(IFACE_MODES + 4 * (uint32_t)word(IFACE_TOP)) != 10) {
        font_dtor(&italic);
        font_dtor(&bold);
        font_dtor(&plain);
        return;
    }
    int wide = word(SCREEN_W) != 800;
    struct game_buffer *buf = obj(MAIN_BUFFER);
    for (int i = 0; i < 4; i++) buffer_box_sprite(buf, (const int32_t *)&bw->box[i], obj(FRAME_BOX));
    game_main_interface_redraw_complete(game_main_interface);
    graphic_win_soft_update_2(game_main_interface);
    int unit_h = wide ? 75 : 50;
    int size = wide ? 12 : 10;
    const char *face = *(const char **)game_at(FONT_FACE);
    font_init(&plain, face, size, 0);
    font_init(&italic, face, size, 2);
    font_init(&bold, face, size, 1);
    buffer_set_font(buf, &plain, &bold, &italic, NULL);
    buffer_set_text_color(buf, word(TEXT_COLOR), -1, 1, 1);

    const struct unit_proto *pa = proto_of(veh_a), *pb = proto_of(veh_b);
    int probes = pa->plan == PLAN_PROBE && pb->plan == PLAN_PROBE;
    int psi = 0;
    if (odds_a >= 0 && odds_b >= 0 &&
        (game_weapons[pa->weapon].offense < 0 || game_armor[pb->armor].defense < 0 || game_vehs[veh_a].faction == 0))
        psi = 1;
    int fa = game_vehs[veh_a].faction, fb = game_vehs[veh_b].faction;
    const struct ui_rect *b0 = &bw->box[0], *b1 = &bw->box[1];
    struct ui_rect r_a = {b0->left + 3, b0->top + 3, b0->right - 3, b0->bottom - 3};
    struct ui_rect r_b = {b1->left + 3, b1->top + 3, b1->right - 3, b1->bottom - 3};
    buffer_set_font(buf, game_find_font(0xe, 1), NULL, NULL, NULL);

    int32_t rect[4];
    report_side(buf, fa, game_vehs[veh_a].proto, &bw->box[2], rect);
    report_side(buf, fb, game_vehs[veh_b].proto, &bw->box[3], rect);
    ((int(__attribute__((stdcall)) *)(void *, const void *, const void *)) * (void **)game_at(UNION_RECT))(rect, &bw->box[2], &bw->box[3]);

    for (int cur = veh_a;; cur = veh_b) {
        int side = cur == veh_b;  // 0 the attacker, 1 the defender
        struct ui_rect *r = side ? &r_b : &r_a;
        int width = r->right - r->left, left = r->left, top = r->top, half = width / 2;
        buffer_set_clip(buf, (const int32_t *)r);
        const struct veh *v = &game_vehs[cur];
        const struct unit_proto *p = &game_protos[v->proto];
        if (wide) {
            game_veh_draw(buf, cur, (half - unit_h) / 2 + left, top, 0, 0, 0);
            if (veh_hp(cur) == 0) {
                int y = unit_h / 2 / 2 + top;
                buffer_set_font(buf, &bold, NULL, NULL, NULL);
                buffer_set_text_color(buf, 0x6a, 0, 1, 1);
                clear_text();
                cat(label(p->plan == PLAN_ARTIFACT ? L_DEAD_ARTIFACT : v->faction == 0 ? L_DEAD_NATIVE : L_DEAD));
                buffer_write_cent_l_5(buf, game_battle_text, left, y, half, (int)strlen(game_battle_text));
            }
        }
        int x = left;
        int y = (wide ? unit_h : 4) + top;

        // The unit's name: a foreign faction's adjective before the design's name, or (another language) its noun after.
        clear_text();
        int f = v->faction;
        const struct faction_def *fd = &game_faction_defs[f];
        if (f && f != word(CURRENT_PLAYER) && !word(LANGUAGE)) {
            cat(fd->adjective);
            cat(text(S_SPACE));
        }
        cat(p->name);
        if (f && f != word(CURRENT_PLAYER) && word(LANGUAGE)) {
            cat(text(S_SPACE));
            cat(text(S_OPEN));
            *(int32_t *)game_at(PARSE_PLURAL) = fd->noun_plural;
            *(int32_t *)game_at(PARSE_GENDER) = fd->noun_gender;
            cat(fd->noun);
            cat(text(S_CLOSE));
        }
        if (word(GAME_STATE) & 0x80) {
            cat(text(S_OPEN));
            cat_number(cur);
            cat(text(S_CLOSE));
        }
        buffer_set_font(buf, game_find_font(wide ? 16 : 12, 1), NULL, NULL, NULL);
        faction_color(buf, side ? fb : fa);
        y = buffer_wrap_cent_4(buf, game_battle_text, left, y, wide ? half : width);
        buffer_set_font(buf, &plain, NULL, NULL, NULL);
        buffer_set_text_color(buf, word(TEXT_COLOR), -1, 1, 1);
        if (wide) {
            x = half + left;
            y = top + 5;
        }

        clear_text();
        game_say_stats_3(game_battle_text, v->proto);
        y = buffer_wrap_3(buf, game_battle_text, x, y, half);

        // The weapon (or armour) and its strength.
        if (!probes) {
            clear_text();
            int armour = side && (!(flags & 2) || game_chassis[p->chassis].triad == TRIAD_SEA);
            if (psi) cat(label(L_PSI));
            else if (armour) cat(game_strings_get(game_strings, game_armor[p->armor].name));
            else cat(game_strings_get(game_strings, game_weapons[p->weapon].name));
            if (odds_a >= 0 && odds_b >= 0) {
                cat(text(S_COLON));
                int triad_b = game_chassis[pb->chassis].triad;
                int n;
                if (armour) n = psi ? word(PSI_DEFENSE + 4 * (uint32_t)triad_b) : armor_proto(v->proto, -1, 0);
                else n = psi ? word(PSI_OFFENSE + 4 * (uint32_t)triad_b) : offense_proto(v->proto, -1, 0);
                cat_number(n);
                y = buffer_wrap_3(buf, game_battle_text, x, y, half);
            }
        }

        // Morale against the other side's faction, with the battle's morale bonus.
        clear_text();
        game_say_morale_2(cur, side ? fa : fb);
        cat(text(S_COLON));
        int pct = battlewin_morale_pct(game_battle_morale[side]);
        if (pct >= 0) cat(text(S_PLUS_MORALE));
        cat_number(pct);
        cat(text(S_PCT_MORALE));
        cat(text(S_SPACE));
        cat(text(S_SPACE));
        y = buffer_wrap_3(buf, game_battle_text, x, y, half);

        // The modifiers, a line each.
        clear_text();
        for (int i = 0; i < game_battle_mod_count[side]; i++) {
            cat(game_battle_mod_label[side * 4 + i]);
            cat(text(S_SPACE));
            int m = game_battle_mod[side * 4 + i];
            if (m >= 0) cat(text(S_PLUS_MOD));
            cat_number(m);
            cat(text(S_PCT_MOD));
            y = buffer_wrap_3(buf, game_battle_text, x, y, half);
            clear_text();
        }

        // The odds and the hit points.
        clear_text();
        cat(label(L_ODDS));
        cat(text(S_COLON));
        cat(text(S_ODDS_OPEN));
        int odds = side ? odds_b : odds_a;
        cat_number(battlewin_odds_whole(odds));
        cat(text(S_DOT));
        int hundredths = battlewin_odds_hundredths(odds);
        if (hundredths < 10) cat(text(S_ZERO));
        cat_number(hundredths);
        cat(text(S_ODDS_CLOSE));
        y = buffer_wrap_3(buf, game_battle_text, x, y, half);
        clear_text();
        cat(label(L_HP));
        cat(text(S_COLON));
        cat(text(S_HP_OPEN));
        cat_number(veh_hp(cur));
        cat(text(S_HP_CLOSE));
        buffer_wrap_3(buf, game_battle_text, x, y, half);
        if (cur == veh_b) break;
    }

    *(int32_t *)game_at(ICON_SCALE) = -1;
    *(int32_t *)game_at(ICON_SCALE_DIV) = -1;
    buffer_set_clip(buf, game_at(MAIN_RECT));
    graphic_win_update_3(obj(MAIN_INTERFACE), 0);
    ((void (*)(void))game_at(CURSOR_REFRESH))();
    battlewin_pulse_timer(bw);
    font_dtor(&italic);
    font_dtor(&bold);
    font_dtor(&plain);
}

// ---- Hook table ----------------------------------------------------------------------------------------------

static const struct hook battlewin_hooks[] = {
    UI_HOOK(0x4219b0, battlewin_static_init, 0xb9, 0xd8, 0xee, 0x6e, 0x00),  // mov ecx, BattleWin; call ctor
    // NOT HOOKED (see the header): UI_HOOK(0x4219d0, battlewin_atexit, 0xb9, 0xd8, 0xee, 0x6e, 0x00),       // mov ecx, BattleWin; jmp dtor
    UI_HOOK(0x4219e0, battlewin_init, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x88, 0x05, 0x00, 0x00),  // sub esp, 0x588
    UI_HOOK(0x421b20, battlewin_pulse_timer, 0x6a, 0x05, 0x68, 0x88, 0x13, 0x00, 0x00),
    UI_HOOK_CALL(0x421b40, battlewin_stop_timer, 0x83, 0xc1, 0x08, 0xe9, 0xe8, 0x4b, 0x1f, 0x00),  // add ecx, 8; jmp Time_stop
    UI_HOOK(0x422c50, battlewin_clear, 0x56, 0x8b, 0xf1, 0x68, 0x28, 0xd5, 0x78, 0x00),
    UI_HOOK(0x422cc0, battlewin_on_status, 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08),
    // NOT HOOKED (see the header): UI_HOOK(0x422dc0, battlewin_on_iface_button_clicked, 0x55, 0x8b, 0xec, 0xe8, 0xb8, 0xa5, 0x03, 0x00),
    // NOT HOOKED (see the header): UI_HOOK(0x422de0, battlewin_on_iface_group_clicked, 0x55, 0x8b, 0xec, 0x83, 0x7d, 0x08, 0x01),
    UI_HOOK(0x422e10, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_left_click: ret 8
    UI_HOOK(0x422e20, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_right_click
    UI_HOOK(0x422e30, battlewin_on_iface_left_down, 0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x0c),
    UI_HOOK(0x422e70, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_right_down
    UI_HOOK(0x422e80, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_mouse_move
    UI_HOOK(0x422e90, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_mouse_leave
    UI_HOOK(0x422ea0, battlewin_noop, 0xc2, 0x08, 0x00, 0x90, 0x90),  // on_iface_selected
    // NOT HOOKED (see the header): UI_HOOK(0x422eb0, battlewin_timer_callback, 0xb9, 0xd8, 0xee, 0x6e, 0x00),  // the daemon: mov ecx, BattleWin; jmp
    // NOT HOOKED (see the header): UI_HOOK(0x422ec0, battlewin_timer_callback, 0xb9, 0xd8, 0xee, 0x6e, 0x00),
    // NOT HOOKED (see the header): UI_HOOK_CALL(0x422ed0, battlewin_dtor, 0x83, 0xc1, 0x08, 0xe9, 0x28, 0x33, 0x1f, 0x00),  // add ecx, 8; jmp Time_dtor
    UI_HOOK(0x422ee0, battlewin_ctor, 0x56, 0x8b, 0xf1, 0x8d, 0x4e, 0x08),
    UI_HOOK(0x421b50, battlewin_battle_report, 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0xc1, 0x2b, 0x65, 0x00),
};

struct hook_module battlewin_module = {"battlewin", battlewin_hooks, UI_HOOK_COUNT(battlewin_hooks), NULL, NULL, -1};
