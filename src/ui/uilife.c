// The destructors of the screens' objects in 0x400000-0x47ffff and of the parts they share, and the constructors that no
// screen module rebuilt: module `uilife`.
//
// Most screens are one global object, built by a static initializer when the program starts and taken apart by its atexit
// handler when it ends (statinit.c); a few (the Popup) are also built on the stack. A destructor sets each part's vtables
// back to its own class's and runs the parts' destructors in the reverse order of their construction, most of them inlined
// by the compiler (a Scroll with its two buttons, a list and its base, a combined widget, a text viewer). Nothing a scene can
// see happens at the end of the program, and a plant in a destructor of a stack Popup changed no snap (popup.c), so these
// are checked on twins (as life.c does for the toolkit): the sweep builds two objects with the game's own constructor, runs
// the original's destructor on one and ours on the other, and compares every word (a word that points into its own object
// matches the same place in the other; a word that holds a heap block or a GDI handle only by whether it is set), the
// game's list head 0x9b3374 and the Sprites' byte count 0x9b6618, the answer, and the heap calls each run made. A
// constructor's check runs the original's on one block and ours on the other, then takes both apart with the original's
// destructor.
//
// A member's destructor does nothing to a member that was never used (a Time that never ran, a Buffer with no bits, a
// Model with no parts), so before a check the sweep gives some members work: Sprites get pixels and button groups are
// filled (their close clears them). The rest of the calls into such members are covered by the order of the calls around
// them only; the plants that checked each function are those that the twins can show (a member's destructor left out
// whose class writes its vtables or frees, a wrong answer, a word left unwritten).
//
// Here: the Popup and its parts (lists, combined widget, picture Sprite), the Popup with a window member (0x421400, built on
// the stack by 0x409200), MapWin, the credits, the Datalinks, DiploWin (and its constructor), NumDlg, MainInterface, the
// interlude player, MultiWin (and its constructor), NetMsg, the interface's sprite set (0x455f10/0x456010), the dialogs'
// list's constructor, MapWin's constructor, the BasePop's deleting destructor and two of its slots that hand on to its
// combined widget, the RadioButton's own destructor part, and the deleting destructors and virtual-table thunks of each. BaseWin's, FileBox's, DiploPop's and
// MessageWin's destructors are written in their own files and hooked here.
//
// The game's calls run the original in shadow mode (the destructors free blocks of the game's heap, which a check cannot
// rewind); in normal mode they run ours.
//
// What each destructor is given: `this` as the compiler passed it, which for a part reached through a virtual base is the
// part's own address (0x406910 is given the combined widget's GraphicWin, 0x188 into it; 0x4066c0 a list's virtual base,
// 0x28 into the list; 0x420f90 MapWin's GraphicWin, 0x21a6c in).
//
// Differences that cannot be seen: the exception frames are not reproduced.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/game.h"
#include "../engine/hooks.h"
#include "../engine/quiet.h"
#include "../engine/shadow.h"

#define UL_THIS __attribute__((thiscall))
#define UILIFE (&uilife_module)
extern struct hook_module uilife_module;

#define U32(p, off) (*(uint32_t *)((uint8_t *)(p) + (off)))
#define I32(p, off) (*(int32_t *)((uint8_t *)(p) + (off)))
#define PTR(p, off) (*(uint8_t **)((uint8_t *)(p) + (off)))

typedef void(UL_THIS *m0_fn)(void *);
typedef void(UL_THIS *m1_fn)(void *, int);
static void m0(uint32_t addr, void *p) { ((m0_fn)game_at(addr))(p); }

// The game's operator delete (0x64557f) and free (0x644ef2).
static void op_delete(void *p) { ((void (*)(void *))game_at(0x64557f))(p); }

// Entry `i` of the virtual base table whose pointer is the word at `p`.
static int32_t vbt(const uint8_t *p, int i) { return ((const int32_t *)(uintptr_t)U32(p, 0))[i]; }

// An object of the string list's classes deleted through its virtual base: the vtable of the part the object's first word
// points to, entry 1, gives the part, whose slot 0 is the deleting destructor.
static void vdelete(uint8_t *o) {
    uint8_t *part = o + vbt(o, 1);
    ((m1_fn)(*(void ***)part)[0])(part, 1);
}

// ---- The string list's destructor, inlined ----------------------------------------------------------------------------
//
// A list (head 8, cursor 0xc, count 0x10, index 0x14) empties itself: for each node from the head, the cursor moves on to
// the next, the list's own slot 1 (kill_entry) is given the item, the item is deleted, the node's item cleared and the node
// deleted, and the head moves to the cursor. The count is read again after each node.
static void list_empty(uint8_t *l) {
    if (U32(l, 8)) {
        for (int i = 0; i < I32(l, 0x10); i++) {
            uint8_t *node = PTR(l, 8);
            U32(l, 0xc) = U32(node, 0xc);
            uint8_t *item = PTR(node, 8);
            ((m1_fn)(*(void ***)l)[1])(l, (int)(uintptr_t)item);
            if (item) vdelete(item);
            U32(PTR(l, 8), 8) = 0;
            if (U32(l, 8)) vdelete(PTR(l, 8));
            U32(l, 8) = U32(l, 0xc);
        }
        U32(l, 8) = 0, U32(l, 0x14) = 0, U32(l, 0x10) = 0;
    }
    U32(l, 0x14) = 0;
}

// 0x4066c0: a list of the dialogs' kind (vtables 0x6698c4 and 0x6698c0), given its virtual base 0x28 in: emptied as its own
// class, then as the StringStruct it derives from (vtables 0x6693a4 and 0x6693a0).
void UL_THIS dlglist_dtor(uint8_t *vb) {
    uint8_t *l = vb - 0x28;
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    list_empty(l);
    U32(l, 0) = game_va(0x6693a4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6693a0);
    list_empty(l);
}

// The list's virtual base, after the list: its vtable, and the game's list head given back the word the constructor kept.
static void listbase_end(uint8_t *vb) {
    U32(vb, 0) = game_va(0x6693ac);
    U32(game_at(0x9b3374), 0) = U32(vb, 4);
}

// 0x406820: the destructor of an object that holds such a list at its start (0x30 bytes: a 0x737cd8 array's element).
void UL_THIS dlglist_owner_dtor(uint8_t *o) {
    dlglist_dtor(o + 0x28);
    listbase_end(o + 0x28);
}

// 0x406670: the list's deleting destructor, given its virtual base. The block is freed only when the word the constructor
// kept is 0 (it is then the outermost array element); the list head is cleared either way.
void *UL_THIS dlglist_scalar_dtor(uint8_t *vb, int flag) {
    uint8_t *l = vb - 0x28;
    dlglist_dtor(vb);
    U32(vb, 0) = game_va(0x6693ac);
    uint32_t kept = U32(vb, 4);
    U32(game_at(0x9b3374), 0) = kept;
    if ((flag & 1) && l) {
        if (!kept) game_free(l);
        U32(game_at(0x9b3374), 0) = 0;
    }
    return l;
}

// 0x406850: a Sprite's destructor (an element of the art's sprite arrays), a jump to the Sprite's own.
void UL_THIS sprite_elem_dtor(void *s) { m0(0x5e3820, s); }

// ---- The combined widget's parts ------------------------------------------------------------------------------------
//
// 0x406910, given the widget's GraphicWin (0x188 into it): the parts' vtables set back to the widget's (0x669be8 and
// 0x669be0 the GraphicWin's and its Buffer's, 0x669bd4 the Dialog's, with the displacement words before them), the
// widget closed (0x612960), then its members unmade in reverse: the ListBox (0x184, its Buffer side), the StringBox
// (0xfc), the CheckBox (0x74, its Win side) and the RadioButton (0x44: its vtables back to its own, then its close), and
// last the RadioButton's Dialog-side member (0x48).
void UL_THIS widget_parts_dtor(uint8_t *p) {
    uint8_t *w = p - 0x188;
    int32_t win = vbt(w, 1), dlg = vbt(w, 2);
    U32(w, win) = game_va(0x669be8);
    U32(w, win + 0x444) = game_va(0x669be0);
    U32(w, dlg) = game_va(0x669bd4);
    I32(w, win - 4) = win - 0x188;
    I32(w, dlg - 4) = dlg - 0xba0;
    m0(0x612960, w);
    // (the original tests the widget's address for null before each member: never so)
    m0(0x611a20, w + 0x184);
    m0(0x610120, w + 0xfc);
    m0(0x60e740, w + 0x74);
    uint8_t *rb = w + 0x44;
    int32_t rwin = vbt(rb, 1), rdlg = vbt(rb, 2);
    U32(rb, rwin) = game_va(0x669a6c);
    U32(rb, rwin + 0x444) = game_va(0x669a64);
    U32(rb, rdlg) = game_va(0x669a58);
    I32(rb, rwin - 4) = rwin - 0x18;
    I32(rb, rdlg - 4) = rdlg - 0xa30;
    m0(0x60d1b0, rb);
    m0(0x609ec0, w + 0x48);
}

// ---- The Popup ------------------------------------------------------------------------------------------------------

// A Scroll's destructor, inlined: its vtables, its close, its two buttons (each a FlatButton: vtables, close, then the
// BaseButton's destructor) and its GraphicWin.
static void flat_button_end(uint8_t *b) {
    U32(b, 0) = game_va(0x669754);
    U32(b, 0x444) = game_va(0x66974c);
    m0(0x607da0, b);
    m0(0x607040, b);
}
static void scroll_end(uint8_t *s) {
    U32(s, 0) = game_va(0x669d58);
    U32(s, 0x444) = game_va(0x669d50);
    m0(0x605370, s);
    flat_button_end(s + 0x15f8);
    flat_button_end(s + 0xaac);
    m0(0x5d4dd0, s);
}

// A list member of a BasePop (at `l`; its virtual base 0x1c in, the base after it 0x28 in): its vtables, emptied by the
// StringStruct's remove_all, its index cleared, closed, and its base ended.
static void basepop_list_end(uint8_t *l) {
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    m0(0x402970, l);
    U32(l, 0x14) = 0;
    m0(0x401060, l + 0x1c);
    listbase_end(l + 0x28);
}

// 0x406c00: the Popup's destructor. Its own part (vtables 0x6695c8/0x6695c0): its scroll bar closed, the Popup closed
// (0x600f00), the scroll bar unmade; then the BasePop's (vtables 0x6698d4/0x6698cc): closed again, its Time (0x3098), the
// combined widget (0x21d0: its parts, its Dialog 0x2d70, its GraphicWin), its two lists (0x2180, 0x2150), its picture
// Sprite (0x2118), its two buttons (0x15a8, 0xa5c), its arena (0xa28) and its GraphicWin.
void UL_THIS popup_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x6695c8);
    U32(o, 0x444) = game_va(0x6695c0);
    m0(0x605370, o + 0x3230);
    m0(0x600f00, o);
    scroll_end(o + 0x3230);
    U32(o, 0) = game_va(0x6698d4);
    U32(o, 0x444) = game_va(0x6698cc);
    m0(0x600f00, o);
    m0(0x5fa870, o + 0x3098);
    widget_parts_dtor(o + 0x2358);
    m0(0x608e10, o + 0x2d70);
    m0(0x5d4dd0, o + 0x2358);
    basepop_list_end(o + 0x2180);
    basepop_list_end(o + 0x2150);
    m0(0x5e3820, o + 0x2118);
    flat_button_end(o + 0x15a8);
    flat_button_end(o + 0xa5c);
    m0(0x5d45b0, o + 0xa28);
    m0(0x5d4dd0, o);
}

// 0x406bd0: the Popup's deleting destructor.
void *UL_THIS popup_scalar_dtor(uint8_t *o, int flag) {
    popup_dtor(o);
    if (flag & 1) op_delete(o);
    return o;
}

// ---- Helpers for the screens below ----------------------------------------------------------------------------------

static void call1(uint32_t addr, void *p, int a) { ((m1_fn)game_at(addr))(p, a); }

// The C runtime's array helpers: the destructor iterator 0x6456e4 (each element's destructor, last first) and the
// constructor iterator 0x6457c2 (each element built, first first, with the destructor kept for unwinding).
typedef void(__attribute__((stdcall)) * vec_dtor_fn)(void *, uint32_t, int, void *);
typedef void(__attribute__((stdcall)) * vec_ctor_fn)(void *, uint32_t, int, void *, void *);
static void vec_dtor(void *p, uint32_t size, int count, uint32_t dtor) {
    ((vec_dtor_fn)game_at(0x6456e4))(p, size, count, game_at(dtor));
}
static void vec_ctor(void *p, uint32_t size, int count, uint32_t ctor, uint32_t dtor) {
    ((vec_ctor_fn)game_at(0x6457c2))(p, size, count, game_at(ctor), game_at(dtor));
}

// 0x4327a0: a flic player's destructor (0xae4 bytes: the player's close 0x629df0, its Palette 0x5bc and its Buffer 4).
void UL_THIS flic_member_dtor(uint8_t *p) {
    m0(0x629df0, p);
    m0(0x5fe2e0, p + 0x5bc);
    m0(0x5d7410, p + 4);
}

// A 3-D viewer of the design kind (vtables 0x66a038 and 0x66a030), inlined: its close 0x614f30, its Model (0xb4c) and its
// GraphicWin.
static void viewer3d_end(uint8_t *p) {
    U32(p, 0) = game_va(0x66a038);
    U32(p, 0x444) = game_va(0x66a030);
    m0(0x614f30, p);
    m0(0x616200, p + 0xb4c);
    m0(0x5d4dd0, p);
}

// A text viewer (vtables 0x66adc8 and 0x66adc0, its close 0x629210; its list 0x2b70 with the list's virtual base at
// 0x2b98, its scroll bar 0xa20), as DiploWin and MainInterface inline it: the list emptied by the StringStruct's
// remove_all (0x402970) as its own class and again as the StringStruct, then the scroll bar and the GraphicWin.
static void textview_end_inline(uint8_t *v) {
    U32(v, 0) = game_va(0x66adc8);
    U32(v, 0x444) = game_va(0x66adc0);
    m0(0x629210, v);
    uint8_t *l = v + 0x2b70;
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    m0(0x402970, l);
    U32(l, 0x14) = 0;
    U32(l, 0) = game_va(0x6693a4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6693a0);
    m0(0x402970, l);
    U32(l, 0x14) = 0;
    listbase_end(v + 0x2b98);
    scroll_end(v + 0xa20);
    m0(0x5d4dd0, v);
}

// The same viewer as the Datalinks' destructor has it: the list by its own destructor (0x4066c0), the scroll bar by
// 0x406e60.
static void textview_end_call(uint8_t *v) {
    U32(v, 0) = game_va(0x66adc8);
    U32(v, 0x444) = game_va(0x66adc0);
    m0(0x629210, v);
    dlglist_dtor(v + 0x2b98);
    listbase_end(v + 0x2b98);
    m0(0x406e60, v + 0xa20);
    m0(0x5d4dd0, v);
}

// The deleting destructors all have one shape: the destructor, the block given back to operator delete when bit 0 of
// the flag is set, and the object answered.
#define SCALAR_DTOR(name, dtor)                         \
    void *UL_THIS name(uint8_t *o, int flag) {          \
        dtor(o);                                        \
        if (flag & 1) op_delete(o);                     \
        return o;                                     \
    }
// The virtual-table thunks: `this` stepped back to the object's start by a constant, or by the displacement word the
// constructor left before the part (and a constant), then a jump.
#define THUNK_SUB(name, target, k) \
    void *UL_THIS name(uint8_t *p, int flag) { return target(p - (k), flag); }
#define THUNK_DISP(name, target, disp, k) \
    void *UL_THIS name(uint8_t *p, int flag) { return target(p - I32(p, disp) - (k), flag); }

// ---- The combined widget's whole destructors --------------------------------------------------------------------------

// 0x406af0: the combined widget's destructor as the outermost class: its parts, its Dialog (0xba0) and its GraphicWin
// (0x188, the virtual base).
void UL_THIS widget_dtor(uint8_t *w) {
    widget_parts_dtor(w + 0x188);
    m0(0x608e10, w + 0xba0);
    m0(0x5d4dd0, w + 0x188);
}

// 0x407100: its deleting destructor, given the GraphicWin.
void *UL_THIS widget_scalar_dtor(uint8_t *p, int flag) {
    uint8_t *w = p - 0x188;
    widget_parts_dtor(p);
    m0(0x608e10, w + 0xba0);
    m0(0x5d4dd0, p);
    if (flag & 1) op_delete(w);
    return w;
}
THUNK_DISP(widget_thunk_win, widget_scalar_dtor, -4, 0)           // 0x4070f0
THUNK_DISP(widget_thunk_buf, widget_scalar_dtor, -0x448, 0x444)   // 0x407280
THUNK_DISP(widget_thunk_dlg, widget_scalar_dtor, -4, 0xa18)       // 0x4072a0

// ---- MapWin -----------------------------------------------------------------------------------------------------------

// 0x420f90: MapWin's destructor, given its GraphicWin (the virtual base, 0x21a6c in): the GraphicWin's vtables set back
// to MapWin's (0x66a57c, 0x66a574) with the displacement word before it, the view cleared (0x462870 with 0), then the
// members in reverse: four 0xabc-byte texture sets (0x625310), three Fonts (0x618ee0), three Buffers, a Texture, and the
// two arrays of Textures (0xc4 and 4 of 0x260 bytes).
void UL_THIS mapwin_dtor(uint8_t *vb) {
    uint8_t *o = vb - 0x21a6c;
    int32_t d = vbt(o, 1);
    U32(o, d) = game_va(0x66a57c);
    U32(o, d + 0x444) = game_va(0x66a574);
    I32(o, d - 4) = d - 0x21a6c;
    call1(0x462870, o, 0);
    vec_dtor(vb - 0x2b18, 0xabc, 4, 0x625310);
    m0(0x618ee0, vb - 0x2b4c);
    m0(0x618ee0, vb - 0x2b78);
    m0(0x618ee0, vb - 0x2ba4);
    m0(0x5d7410, vb - 0x3134);
    m0(0x5d7410, vb - 0x36bc);
    m0(0x5d7410, vb - 0x3c44);
    m0(0x6252b0, vb - 0x3f60);
    vec_dtor(vb - 0x210e0, 0x260, 0xc4, 0x6252b0);
    vec_dtor(vb - 0x21a60, 0x260, 4, 0x6252b0);
}

// 0x4210d0: as the outermost class (given the object): the destructor, then the GraphicWin's.
void UL_THIS mapwin_whole_dtor(uint8_t *o) {
    mapwin_dtor(o + 0x21a6c);
    m0(0x5d4dd0, o + 0x21a6c);
}

// 0x421830: the deleting destructor, given the GraphicWin.
void *UL_THIS mapwin_scalar_dtor(uint8_t *vb, int flag) {
    uint8_t *o = vb - 0x21a6c;
    mapwin_dtor(vb);
    m0(0x5d4dd0, vb);
    if (flag & 1) op_delete(o);
    return o;
}
THUNK_DISP(mapwin_thunk, mapwin_scalar_dtor, -4, 0)  // 0x421820

// 0x4626e0: MapWin's constructor. As the outermost class (flag set) it sets its virtual base table pointer and builds its
// GraphicWin; then the members in order (the two arrays of Textures, a Texture, three Buffers, three Fonts, the four
// texture sets), the GraphicWin's vtables and displacement word as the destructor sets them, and its first words.
void *UL_THIS mapwin_ctor(uint8_t *o, int most) {
    if (most) {
        U32(o, 0) = game_va(0x66c870);
        m0(0x5d4cf0, o + 0x21a6c);
    }
    vec_ctor(o + 0xc, 0x260, 4, 0x6252a0, 0x6252b0);
    vec_ctor(o + 0x98c, 0x260, 0xc4, 0x6252a0, 0x6252b0);
    m0(0x6252a0, o + 0x1db0c);
    m0(0x5d7210, o + 0x1de28);
    m0(0x5d7210, o + 0x1e3b0);
    m0(0x5d7210, o + 0x1e938);
    m0(0x618ea0, o + 0x1eec8);
    m0(0x618ea0, o + 0x1eef4);
    m0(0x618ea0, o + 0x1ef20);
    vec_ctor(o + 0x1ef54, 0xabc, 4, 0x6252e0, 0x625310);
    int32_t d = vbt(o, 1);
    U32(o, d) = game_va(0x66a57c);
    U32(o, d + 0x444) = game_va(0x66a574);
    I32(o, d - 4) = d - 0x21a6c;
    U32(o, 0x1dd74) = 0, U32(o, 4) = 0, U32(o, 0x1dd80) = 0, U32(o, 0x1dd8c) = 0, U32(o, 0x21a44) = 0, U32(o, 0x1ef4c) = 0;
    I32(o, 0x1eec0) = -9999;
    I32(o, 0x1eec4) = -1;
    return o;
}

// ---- The BasePop's small entries ---------------------------------------------------------------------------------

// 0x406b40: the BasePop's deleting destructor (its destructor is 0x4064d0).
void *UL_THIS basepop_scalar_dtor(uint8_t *o, int flag) {
    m0(0x4064d0, o);
    if (flag & 1) op_delete(o);
    return o;
}

// 0x406b70 and 0x406ba0: two of the BasePop's slots handed on to its combined widget (0x21d0) through the widget's
// GraphicWin part, slots 0xc0 and 0xc4, with both arguments.
typedef void(UL_THIS *m2_fn)(void *, uint32_t, uint32_t);
static void widget_forward(uint8_t *o, int slot, uint32_t a, uint32_t b) {
    uint8_t *part = o + 0x21d0 + vbt(o + 0x21d0, 1);
    ((m2_fn)(*(void ***)part)[slot / 4])(part, a, b);
}
void UL_THIS basepop_forward_c0(uint8_t *o, uint32_t a, uint32_t b) { widget_forward(o, 0xc0, a, b); }
void UL_THIS basepop_forward_c4(uint8_t *o, uint32_t a, uint32_t b) { widget_forward(o, 0xc4, a, b); }

// 0x406a90: the RadioButton's own part of its destructor, given its Win part (0x18 in): its vtables back to its own with
// the displacement words, then its close (0x60d1b0).
void UL_THIS radio_parts_dtor(uint8_t *p) {
    uint8_t *rb = p - 0x18;
    int32_t rwin = vbt(rb, 1);
    U32(rb, rwin) = game_va(0x669a6c);
    U32(rb, vbt(rb, 1) + 0x444) = game_va(0x669a64);
    U32(rb, vbt(rb, 2)) = game_va(0x669a58);
    I32(rb, vbt(rb, 1) - 4) = vbt(rb, 1) - 0x18;
    I32(rb, vbt(rb, 2) - 4) = vbt(rb, 2) - 0xa30;
    m0(0x60d1b0, rb);
}

// ---- The Popup with a window member (built on the stack by 0x409200) ----------------------------------------------------

// 0x421400: the member at 0x537c (a window of the 0x66ff40 class, its destructor 0x5f88a0; the original passes null
// when the object is null), then the Popup's destructor.
void UL_THIS popupwin_dtor(uint8_t *o) {
    m0(0x5f88a0, o ? o + 0x537c : NULL);
    popup_dtor(o);
}
SCALAR_DTOR(popupwin_scalar_dtor, popupwin_dtor)                       // 0x421640
THUNK_SUB(popupwin_thunk_buf, popupwin_scalar_dtor, 0x444)             // 0x421980
THUNK_SUB(popupwin_thunk_win, popupwin_scalar_dtor, 0x537c)            // 0x421990
THUNK_SUB(popupwin_thunk_winbuf, popupwin_scalar_dtor, 0x57c0)         // 0x4219a0

// ---- The credits ------------------------------------------------------------------------------------------------------

// 0x428e90: vtables 0x66ac58/0x66ac50; the Model's camera released (0x616780), the window closed (0x5d4e40), the button
// at 0x21f8 told to let go (its slot 0x168), the Model (0x2d44), the button, a Buffer, a Font, the GraphicWin at 0x1234
// and the window's own.
void UL_THIS credits_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x66ac58);
    U32(o, 0x444) = game_va(0x66ac50);
    m0(0x616780, o + 0x2d44);
    m0(0x5d4e40, o);
    uint8_t *b = o + 0x21f8;
    ((m0_fn)(*(void ***)b)[0x168 / 4])(b);
    m0(0x616200, o + 0x2d44);
    flat_button_end(b);
    m0(0x5d7410, o + 0x1c70);
    m0(0x618ee0, o + 0x1c48);
    m0(0x5d4dd0, o + 0x1234);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(credits_scalar_dtor, credits_dtor)  // 0x428e60

// ---- The Datalinks ----------------------------------------------------------------------------------------------------

// 0x432290: vtables 0x66af84/0x66af7c/0x66af30, three words cleared, the four text viewers (last first), eleven Fonts,
// the ListBox (0xf670) with its Dialog, the button group (0xf594), the 0x12 buttons' array (0x2a3c), the Model (0x150c),
// the flic player (0xa28) and the GraphicWin.
void UL_THIS datalink_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x66af84);
    U32(o, 0x444) = game_va(0x66af7c);
    U32(o, 0xa14) = game_va(0x66af30);
    U32(o, 0x29e0) = 0, U32(o, 0x2a34) = 0, U32(o, 0x2a38) = 0;
    textview_end_call(o + 0x187f4);
    textview_end_call(o + 0x15c54);
    textview_end_call(o + 0x130b4);
    textview_end_call(o + 0x10514);
    for (uint32_t f = 0x1030c; f >= 0x1017c; f -= 0x28) m0(0x618ee0, o + f);
    m0(0x609ec0, o + 0xf670);
    m0(0x608e10, o + 0x10088);
    m0(0x5d4dd0, o + 0xf670);
    m0(0x62b7f0, o + 0xf594);
    vec_dtor(o + 0x2a3c, 0xb4c, 0x12, 0x406880);
    m0(0x617020, o + 0x150c);
    flic_member_dtor(o + 0xa28);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(datalink_scalar_dtor, datalink_dtor)                // 0x432800
THUNK_SUB(datalink_thunk_buf, datalink_scalar_dtor, 0x444)      // 0x432840

// 0x4325b0: a button group's destructor (an element of MainInterface's array), a jump to the group's close.
void UL_THIS group_elem_dtor(void *g) { m0(0x62b7f0, g); }

// ---- DiploWin ---------------------------------------------------------------------------------------------------------

// 0x444db0: the faction viewer (0xda7c), the ListBox (0xcf70) with its Dialog, the text viewer (0xa388), the 13 buttons'
// array (0x10ac), the Time (0xed0) and the GraphicWin.
void UL_THIS diplowin_dtor(uint8_t *o) {
    viewer3d_end(o + 0xda7c);
    m0(0x609ec0, o + 0xcf70);
    m0(0x608e10, o + 0xd988);
    m0(0x5d4dd0, o + 0xcf70);
    textview_end_inline(o + 0xa388);
    vec_dtor(o + 0x10ac, 0xb4c, 0xd, 0x406880);
    m0(0x5fa870, o + 0xed0);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(diplowin_scalar_dtor, diplowin_dtor)  // 0x445080

// 0x444fc0: DiploWin's constructor: the GraphicWin, the third vtable 0x66a6e4, the Time, the 13 buttons (0x607cf0), the
// text viewer (0x629110), the ListBox (0x609db0 with its most-derived flag, given its part 0x48 before its Win), the
// faction viewer (0x614e50), and DiploWin's own vtables.
void *UL_THIS diplowin_ctor(uint8_t *o) {
    m0(0x5d4cf0, o);
    U32(o, 0xa14) = game_va(0x66a6e4);
    m0(0x5fa860, o + 0xed0);
    vec_ctor(o + 0x10ac, 0xb4c, 0xd, 0x607cf0, 0x406880);
    m0(0x629110, o + 0xa388);
    call1(0x609db0, o + 0xcf28, 1);
    m0(0x614e50, o + 0xda7c);
    U32(o, 0) = game_va(0x66b634);
    U32(o, 0x444) = game_va(0x66b62c);
    U32(o, 0xa14) = game_va(0x66b5e0);
    return o;
}

// 0x4450b0: the constructor of a list of the dialogs' kind (0x30 bytes; virtual base 0x28 in). As the outermost class
// (flag set) it sets its virtual base table pointer, the base's vtable, and keeps the game's list head in the base,
// clearing the head; then the StringStruct's vtables and empty fields, then its own vtables.
void *UL_THIS dlglist_ctor(uint8_t *l, int most) {
    if (most) {
        U32(l, 4) = game_va(0x66b0ec);
        U32(l, 0x28) = game_va(0x6693ac);
        uint32_t *head = game_at(0x9b3374);
        U32(l, 0x2c) = *head;
        *head = 0;
    }
    U32(l, 0) = game_va(0x6693a4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6693a0);
    U32(l, 8) = 0, U32(l, 0xc) = 0, U32(l, 0x10) = 0, U32(l, 0x14) = 0, U32(l, 0x18) = 0;
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    return l;
}

// ---- The interface's sprite set (0x65c bytes, an array of 8 at 0x78e978) --------------------------------------------

// 0x455f10: 0x18 Sprites, 2 more, six single ones, then 3 and 2.
void *UL_THIS spriteset_ctor(uint8_t *o) {
    vec_ctor(o, 0x2c, 0x18, 0x5e37e0, 0x406850);
    vec_ctor(o + 0x420, 0x2c, 2, 0x5e37e0, 0x406850);
    for (uint32_t s = 0x478; s <= 0x554; s += 0x2c) m0(0x5e37e0, o + s);
    vec_ctor(o + 0x580, 0x2c, 3, 0x5e37e0, 0x406850);
    vec_ctor(o + 0x604, 0x2c, 2, 0x5e37e0, 0x406850);
    return o;
}

// 0x456010: the same, unmade in reverse.
void UL_THIS spriteset_dtor(uint8_t *o) {
    vec_dtor(o + 0x604, 0x2c, 2, 0x406850);
    vec_dtor(o + 0x580, 0x2c, 3, 0x406850);
    for (uint32_t s = 0x554; s >= 0x478; s -= 0x2c) m0(0x5e3820, o + s);
    vec_dtor(o + 0x420, 0x2c, 2, 0x406850);
    vec_dtor(o, 0x2c, 0x18, 0x406850);
}

// ---- NumDlg -----------------------------------------------------------------------------------------------------------

// 0x456110: vtables 0x66c3d8/0x66c3d0, the dialog's close (0x5c9330), its two edit lines (0x46b0, 0x3bb0), the viewer
// (0x303c), the scroll bar (0xef0), a Font, the Palette (0xa68) and the GraphicWin.
void UL_THIS numdlg_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x66c3d8);
    U32(o, 0x444) = game_va(0x66c3d0);
    m0(0x5c9330, o);
    m0(0x62c010, o + 0x46b0);
    m0(0x62c010, o + 0x3bb0);
    viewer3d_end(o + 0x303c);
    scroll_end(o + 0xef0);
    m0(0x618ee0, o + 0xebc);
    m0(0x5fe2e0, o + 0xa68);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(numdlg_scalar_dtor, numdlg_dtor)                // 0x456280
THUNK_SUB(numdlg_thunk_buf, numdlg_scalar_dtor, 0x444)      // 0x4562b0

// ---- MainInterface ----------------------------------------------------------------------------------------------------

// 0x45eb80: two Models, the Time, the flic player, two more flic players' array, the Sprites (one array after another, a
// lone one at 0x22dfc), three Fonts, the text viewer, the four button groups, the 0x2a buttons and the GraphicWin.
void UL_THIS maininterface_dtor(uint8_t *o) {
    m0(0x616200, o + 0x25068);
    m0(0x616200, o + 0x25040);
    m0(0x5fa870, o + 0x25034);
    flic_member_dtor(o + 0x24550);
    vec_dtor(o + 0x22f88, 0xae4, 2, 0x4327a0);
    vec_dtor(o + 0x22f30, 0x2c, 2, 0x406850);
    vec_dtor(o + 0x22e28, 0x2c, 6, 0x406850);
    m0(0x5e3820, o + 0x22dfc);
    static const struct { uint32_t off; int n; } sprites[] = {
        {0x22ae4, 0x12}, {0x21e00, 0x4b}, {0x21d7c, 3}, {0x21c74, 6}, {0x21abc, 0xa},
        {0x21904, 0xa},  {0x218ac, 2},    {0x21854, 2}, {0x217a4, 4}, {0x216f4, 4},
    };
    for (unsigned i = 0; i < sizeof sprites / sizeof sprites[0]; i++) vec_dtor(o + sprites[i].off, 0x2c, sprites[i].n, 0x406850);
    m0(0x618ee0, o + 0x216bc);
    m0(0x618ee0, o + 0x21694);
    m0(0x618ee0, o + 0x2166c);
    textview_end_inline(o + 0x1eacc);
    vec_dtor(o + 0x1e878, 0x94, 4, 0x4325b0);
    vec_dtor(o + 0xe00, 0xb4c, 0x2a, 0x406880);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(maininterface_scalar_dtor, maininterface_dtor)              // 0x45f1c0
THUNK_SUB(maininterface_thunk_buf, maininterface_scalar_dtor, 0x444)    // 0x45f1f0

// ---- The interlude player ---------------------------------------------------------------------------------------------

// 0x45f740: vtables 0x66c708/0x66c700, the window closed (0x5d4e40), its list (0xa24) emptied as the interlude's, the
// Buffer at 0xa54 closed and unmade, then the list as the dialogs' kind (by remove_all) and as the StringStruct (inlined
// again), its base, and the GraphicWin.
void UL_THIS interlude_dtor(uint8_t *o) {
    U32(o, 0) = game_va(0x66c708);
    U32(o, 0x444) = game_va(0x66c700);
    m0(0x5d4e40, o);
    uint8_t *l = o + 0xa24;
    list_empty(l);
    m0(0x5d7470, o + 0xa54);
    m0(0x5d7410, o + 0xa54);
    U32(l, 0) = game_va(0x6698c4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6698c0);
    m0(0x402970, l);
    U32(l, 0x14) = 0;
    U32(l, 0) = game_va(0x6693a4);
    U32(l + 4, vbt(l + 4, 1)) = game_va(0x6693a0);
    list_empty(l);
    listbase_end(l + 0x28);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(interlude_scalar_dtor, interlude_dtor)               // 0x45f710
THUNK_SUB(interlude_thunk_buf, interlude_scalar_dtor, 0x444)     // 0x45f910

// ---- MultiWin ---------------------------------------------------------------------------------------------------------

// 0x47a430: the Time, two Fonts, two buttons, five Sprites and two arrays of three, the Buffer and the GraphicWin.
void UL_THIS multiwin_dtor(uint8_t *o) {
    m0(0x5fa870, o + 0x28ac);
    m0(0x618ee0, o + 0x2884);
    m0(0x618ee0, o + 0x285c);
    flat_button_end(o + 0x1d10);
    flat_button_end(o + 0x11c4);
    static const uint32_t sprites[] = {0x1198, 0x116c, 0x113c, 0x1110, 0x10e4};
    for (int i = 0; i < 5; i++) m0(0x5e3820, o + sprites[i]);
    vec_dtor(o + 0x1060, 0x2c, 3, 0x406850);
    vec_dtor(o + 0xfdc, 0x2c, 3, 0x406850);
    m0(0x5d7410, o + 0xa54);
    m0(0x5d4dd0, o);
}
SCALAR_DTOR(multiwin_scalar_dtor, multiwin_dtor)  // 0x47a6c0

// 0x47a590: MultiWin's constructor, the same members built in order, then its vtables 0x66c9f0/0x66c9e8.
void *UL_THIS multiwin_ctor(uint8_t *o) {
    m0(0x5d4cf0, o);
    m0(0x5d7210, o + 0xa54);
    vec_ctor(o + 0xfdc, 0x2c, 3, 0x5e37e0, 0x406850);
    vec_ctor(o + 0x1060, 0x2c, 3, 0x5e37e0, 0x406850);
    static const uint32_t sprites[] = {0x10e4, 0x1110, 0x113c, 0x116c, 0x1198};
    for (int i = 0; i < 5; i++) m0(0x5e37e0, o + sprites[i]);
    m0(0x607cf0, o + 0x11c4);
    m0(0x607cf0, o + 0x1d10);
    m0(0x618ea0, o + 0x285c);
    m0(0x618ea0, o + 0x2884);
    m0(0x5fa860, o + 0x28ac);
    U32(o, 0) = game_va(0x66c9f0);
    U32(o, 0x444) = game_va(0x66c9e8);
    return o;
}

// ---- NetMsg -----------------------------------------------------------------------------------------------------------

// 0x47ada0: its Model (0x538c), then the Popup's destructor.
void UL_THIS netmsg_dtor(uint8_t *o) {
    m0(0x616200, o + 0x538c);
    popup_dtor(o);
}
SCALAR_DTOR(netmsg_scalar_dtor, netmsg_dtor)  // 0x47ad70

// ---- The screens' destructors written in their own files ---------------------------------------------------------------
//
// The bodies are in the screens' files (each with its class's layout); they are hooked here, with the twins' checks.
void UL_THIS basewin_dtor(void *o);
void *UL_THIS basewin_scalar_dtor(void *o, int flag);
void *UL_THIS basewin_operator_delete(void *buf, int flag);
void UL_THIS filebox_dtor(void *o);
void *UL_THIS filebox_scalar_dtor(void *o, int flag);
void *UL_THIS filebox_operator_delete(void *buf, int flag);
void UL_THIS diplopop_dtor(void *o);
void *UL_THIS diplopop_scalar_dtor(void *o, int flag);
void *UL_THIS diplopop_operator_delete(void *buf, int flag);
void UL_THIS messagewin_dtor(void *o);

// ---- Shadow mode: the game's calls run the original ------------------------------------------------------------------

SHADOW_PASS_T(UILIFE, void, dlglist_dtor, (uint8_t * vb), (vb))
SHADOW_PASS_T(UILIFE, void, dlglist_owner_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, dlglist_scalar_dtor, (uint8_t * vb, int flag), (vb, flag))
SHADOW_PASS_T(UILIFE, void, sprite_elem_dtor, (void *s), (s))
SHADOW_PASS_T(UILIFE, void, widget_parts_dtor, (uint8_t * p), (p))
SHADOW_PASS_T(UILIFE, void, popup_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, popup_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void, basewin_dtor, (void *o), (o))
SHADOW_PASS_T(UILIFE, void *, basewin_scalar_dtor, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, basewin_operator_delete, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void, filebox_dtor, (void *o), (o))
SHADOW_PASS_T(UILIFE, void *, filebox_scalar_dtor, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, filebox_operator_delete, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void, diplopop_dtor, (void *o), (o))
SHADOW_PASS_T(UILIFE, void *, diplopop_scalar_dtor, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, diplopop_operator_delete, (void *o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void, messagewin_dtor, (void *o), (o))
SHADOW_PASS_T(UILIFE, void, flic_member_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, widget_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, mapwin_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, mapwin_whole_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, popupwin_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, credits_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, datalink_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, group_elem_dtor, (void * o), (o))
SHADOW_PASS_T(UILIFE, void, diplowin_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, spriteset_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, numdlg_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, maininterface_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, interlude_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, multiwin_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void, netmsg_dtor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, widget_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, widget_thunk_win, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, widget_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, widget_thunk_dlg, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, mapwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, mapwin_thunk, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, popupwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, popupwin_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, popupwin_thunk_win, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, popupwin_thunk_winbuf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, credits_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, datalink_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, datalink_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, diplowin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, numdlg_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, numdlg_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, maininterface_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, maininterface_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, interlude_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, interlude_thunk_buf, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, multiwin_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, netmsg_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void *, diplowin_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, spriteset_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, multiwin_ctor, (uint8_t * o), (o))
SHADOW_PASS_T(UILIFE, void *, dlglist_ctor, (uint8_t * l, int most), (l, most))
SHADOW_PASS_T(UILIFE, void *, mapwin_ctor, (uint8_t * o, int most), (o, most))
SHADOW_PASS_T(UILIFE, void *, basepop_scalar_dtor, (uint8_t * o, int flag), (o, flag))
SHADOW_PASS_T(UILIFE, void, basepop_forward_c0, (uint8_t * o, uint32_t a, uint32_t b), (o, a, b))
SHADOW_PASS_T(UILIFE, void, basepop_forward_c4, (uint8_t * o, uint32_t a, uint32_t b), (o, a, b))
SHADOW_PASS_T(UILIFE, void, radio_parts_dtor, (uint8_t * o), (o))

// ---- The sweep: twins -----------------------------------------------------------------------------------------------

// A class: its size, the game's constructor (thiscall, `this` only, or with a most-derived flag of 1), and the words that
// hold heap blocks after construction (compared by whether they are set).
struct twin_class {
    const char *name;
    uint32_t size;
    uint32_t ctor;
    int ctor_most;  // the constructor takes a most-derived flag (pass 1)
    const uint32_t *slots;  // words that hold heap pointers (compared by whether they are set), 0-terminated
    const uint32_t *lists;  // the string lists the sweep fills with nodes, 0-terminated
    int nargs;              // or the constructor's arguments after `this`
    uint32_t args[3];
    uint32_t ctor2, ctor2_off;  // a member's constructor run after the object's (its offset)
    // What the sweep gives the new object so that its destructor has work to do: blocks filled with 0x5a (offset and
    // length; button groups, which their close clears), and Sprites given pixels (offset and count, 0x2c bytes apart).
    const uint32_t *scribble;
    const uint32_t *sprites;
};

static uint8_t *twin_a, *twin_b;
static uint32_t twin_cap;

static int twins_room(uint32_t size) {
    if (size <= twin_cap) return 1;
    free(twin_a), free(twin_b);
    twin_a = aligned_alloc(16, (size + 15) & ~15u);
    twin_b = aligned_alloc(16, (size + 15) & ~15u);
    twin_cap = twin_a && twin_b ? size : 0;
    return twin_cap != 0;
}

// A stand-in vtable for the nodes and items the sweep puts in a list: deleting one (slot 0, through entry 1 of its first
// word read as a virtual base table, here 0) frees the block.
static void UL_THIS fake_delete(void *o, int flag) { game_free(o); }
static void *fake_vtable[2] = {(void *)fake_delete, NULL};

// Both twins' list at `off` get a ring of `n` nodes, each with an item (blocks of the game's heap).
static void twin_nodes(uint32_t off, int n) {
    for (int k = 0; k < 2; k++) {
        struct game_strlist *l = (struct game_strlist *)((k ? twin_b : twin_a) + off);
        struct game_strnode *first = NULL, *prev = NULL;
        for (int i = 0; i < n; i++) {
            struct game_strnode *nd = game_mem_get(sizeof *nd);
            memset(nd, 0, sizeof *nd);
            nd->pad0 = (int32_t)(uintptr_t)fake_vtable;
            void **item = game_mem_get(16);
            memset(item, 0, 16);
            item[0] = fake_vtable;
            nd->item = item, nd->id = i + 1;
            if (!first) first = nd;
            if (prev) prev->next = nd, nd->prev = prev;
            prev = nd;
        }
        if (first) first->prev = prev, prev->next = first;
        l->head = first, l->cur = first, l->count = n, l->idx = 0;
    }
}

// A Sprite given a block of pixels (8 by 4), counted in the Sprites' byte count as the Sprite's own loader counts it.
static void *sprite_with_pixels(uint8_t *s) {
    U32(s, 0x28) = 0, U32(s, 0x10) = 8, U32(s, 0x14) = 4;
    PTR(s, 4) = game_mem_get(32);
    U32(game_at(0x9b6618), 0) += 32;
    return s;
}

static void twin_build(const struct twin_class *c, uint8_t fill) {
    uint32_t *head = game_at(0x9b3374), saved = *head;
    for (int i = 0; i < 2; i++) {
        uint8_t *o = i ? twin_b : twin_a;
        memset(o, fill, c->size);
        *head = saved;
        typedef void(UL_THIS * m3_fn)(void *, uint32_t, uint32_t, uint32_t);
        if (!c->ctor) continue;
        if (c->ctor_most) ((m1_fn)game_at(c->ctor))(o, 1);
        else if (c->nargs == 3) ((m3_fn)game_at(c->ctor))(o, c->args[0], c->args[1], c->args[2]);
        else if (c->nargs == 1) ((m1_fn)game_at(c->ctor))(o, (int)c->args[0]);
        else m0(c->ctor, o);
        if (c->ctor2) m0(c->ctor2, o + c->ctor2_off);
        for (int k = 0; c->scribble && c->scribble[k + 1]; k += 2) memset(o + c->scribble[k], 0x5a, c->scribble[k + 1]);
        for (int k = 0; c->sprites && c->sprites[k + 1]; k += 2)
            for (uint32_t n = 0; n < c->sprites[k + 1]; n++) sprite_with_pixels(o + c->sprites[k] + 0x2c * n);
    }
    for (int i = 0; c->lists && c->lists[i]; i++) twin_nodes(c->lists[i], fill & 3);
}

static int is_slot(const struct twin_class *c, uint32_t o) {
    for (int i = 0; c->slots && c->slots[i]; i++)
        if (c->slots[i] == o) return 1;
    return 0;
}

// Whether two words match: equal, or both pointing the same place in their own object.
static int same_word(uint32_t x, uint32_t y, uint32_t size) {
    if (x == y) return 1;
    uint32_t da = x - (uint32_t)(uintptr_t)twin_a, db = y - (uint32_t)(uintptr_t)twin_b;
    return da < size && da == db;
}

typedef uint32_t (*twin_fn)(void *o);

// Run `orig` on twin A and `ours` on twin B and compare; a difference is reported to `s`.
// A constructor's check gives `after`, which takes both objects apart again (with the original's destructor); the
// game's words are then put back as they were before the check.
static int twin_check(struct hook_stats *s, const struct twin_class *c, twin_fn orig, twin_fn ours, void (*after)(void *)) {
    static struct quiet_heap_log log_a, log_b;
    // The game's words a destructor moves: the list head, and the bytes the Sprites hold (each Sprite adds its own size
    // and its pixels').
    static const uint32_t globals[] = {0x9b3374, 0x9b6618};
    enum { NG = sizeof globals / sizeof globals[0] };
    uint32_t saved[NG], after_a[NG];
    for (int g = 0; g < NG; g++) saved[g] = U32(game_at(globals[g]), 0);
    // (the clock held, so that what a part keeps of the time, a palette's fade, is the same in both runs)
    if (hooks_hold_time) hooks_hold_time(1);
    quiet_heap_log(&log_a);
    uint32_t ret_a = orig(twin_a);
    quiet_heap_log(NULL);
    for (int g = 0; g < NG; g++) after_a[g] = U32(game_at(globals[g]), 0), U32(game_at(globals[g]), 0) = saved[g];
    quiet_heap_log(&log_b);
    uint32_t ret_b = ours(twin_b);
    quiet_heap_log(NULL);
    if (hooks_hold_time) hooks_hold_time(0);
    int ok = 1;
    if (!same_word(ret_a, ret_b, c->size)) {
        hooks_mismatch(s, ": %s answers 0x%x, original 0x%x", c->name, (unsigned)ret_b, (unsigned)ret_a);
        ok = 0; goto done;
    }
    for (uint32_t o = 0; o + 4 <= c->size; o += 4) {
        uint32_t x = U32(twin_a, o), y = U32(twin_b, o);
        if (is_slot(c, o) ? !x != !y : !same_word(x, y, c->size)) {
            hooks_mismatch(s, ": %s word 0x%x = 0x%x, original 0x%x", c->name, (unsigned)o, (unsigned)y, (unsigned)x);
            ok = 0; goto done;
        }
    }
    for (int g = 0; g < NG; g++) {
        uint32_t now = U32(game_at(globals[g]), 0);
        if (!same_word(after_a[g], now, c->size)) {
            hooks_mismatch(s, ": %s global 0x%x = 0x%x, original 0x%x", c->name, (unsigned)globals[g], (unsigned)now, (unsigned)after_a[g]);
            ok = 0; goto done;
        }
    }
    if (log_a.mallocs != log_b.mallocs || log_a.frees != log_b.frees) {
        hooks_mismatch(s, ": %s heap calls %d/%d, original %d/%d", c->name, log_b.mallocs, log_b.frees, log_a.mallocs, log_a.frees);
        ok = 0; goto done;
    }
done:
    if (after) {
        after(twin_a), after(twin_b);
        for (int g = 0; g < NG; g++) U32(game_at(globals[g]), 0) = saved[g];
    } else {
        // (the Sprites' byte count as if both twins had been taken apart: what twin A's run took off, too)
        uint32_t *bytes = game_at(0x9b6618);
        *bytes -= saved[1] - after_a[1];
    }
    return ok;
}

// A check's two runs: TWIN_FN for a function that answers nothing, TWIN_RET for one that answers a pointer.
#define TWIN_FN(name, call_orig, call_ours)                                  \
    static uint32_t twin_orig_##name(void *o) { call_orig; return 0; }     \
    static uint32_t twin_ours_##name(void *o) { call_ours; return 0; }
#define TWIN_RET(name, call_orig, call_ours)                                          \
    static uint32_t twin_orig_##name(void *o) { return (uint32_t)(uintptr_t)(call_orig); } \
    static uint32_t twin_ours_##name(void *o) { return (uint32_t)(uintptr_t)(call_ours); }

TWIN_FN(popup_dtor, orig_popup_dtor(o), popup_dtor(o))
TWIN_RET(popup_scalar_dtor, orig_popup_scalar_dtor(o, 0), popup_scalar_dtor(o, 0))
TWIN_FN(widget_parts_dtor, orig_widget_parts_dtor((uint8_t *)o + 0x2358), widget_parts_dtor((uint8_t *)o + 0x2358))
TWIN_FN(dlglist_dtor, orig_dlglist_dtor((uint8_t *)o + 0x21a8), dlglist_dtor((uint8_t *)o + 0x21a8))
TWIN_FN(dlglist_owner_dtor, orig_dlglist_owner_dtor((uint8_t *)o + 0x2150), dlglist_owner_dtor((uint8_t *)o + 0x2150))
TWIN_RET(dlglist_scalar_dtor, orig_dlglist_scalar_dtor((uint8_t *)o + 0x21a8, 0), dlglist_scalar_dtor((uint8_t *)o + 0x21a8, 0))
// (the picture Sprite given pixels first, so that its destructor has something to free)
TWIN_FN(sprite_elem_dtor, orig_sprite_elem_dtor(sprite_with_pixels((uint8_t *)o + 0x2118)),
        sprite_elem_dtor(sprite_with_pixels((uint8_t *)o + 0x2118)))

// A window class's three: the destructor, the deleting destructor (given flag 0) and the Buffer side's (given the Buffer,
// 0x444 in).
#define TWIN_WIN(name)                                                                                              \
    TWIN_FN(name##_dtor, orig_##name##_dtor(o), name##_dtor(o))                                                    \
    TWIN_RET(name##_scalar_dtor, orig_##name##_scalar_dtor(o, 0), name##_scalar_dtor(o, 0))                        \
    TWIN_RET(name##_operator_delete, orig_##name##_operator_delete((uint8_t *)o + 0x444, 0),                       \
             name##_operator_delete((uint8_t *)o + 0x444, 0))
TWIN_WIN(basewin)
TWIN_WIN(filebox)
TWIN_WIN(diplopop)
static const uint32_t popup_slots[] = {0x2180 + 8, 0x2180 + 0xc, 0x2150 + 8, 0x2150 + 0xc, 0};
static const uint32_t popup_lists[] = {0x2180, 0x2150, 0};
static const struct twin_class popup_class = {"Popup", 0x537c, 0x4048a0, 0, popup_slots, popup_lists};
TWIN_FN(messagewin_dtor, orig_messagewin_dtor(o), messagewin_dtor(o))

#define AT(k) ((uint8_t *)o + (k))
TWIN_FN(widget_dtor, orig_widget_dtor(AT(0x21d0)), widget_dtor(AT(0x21d0)))
TWIN_RET(widget_scalar_dtor, orig_widget_scalar_dtor(AT(0x2358), 0), widget_scalar_dtor(AT(0x2358), 0))
TWIN_RET(widget_thunk_win, orig_widget_thunk_win(AT(0x2358), 0), widget_thunk_win(AT(0x2358), 0))
TWIN_RET(widget_thunk_buf, orig_widget_thunk_buf(AT(0x2358 + 0x444), 0), widget_thunk_buf(AT(0x2358 + 0x444), 0))
TWIN_RET(widget_thunk_dlg, orig_widget_thunk_dlg(AT(0x21d0 + 0xba0), 0), widget_thunk_dlg(AT(0x21d0 + 0xba0), 0))
TWIN_FN(mapwin_dtor, orig_mapwin_dtor(AT(0x21a6c)), mapwin_dtor(AT(0x21a6c)))
TWIN_FN(mapwin_whole_dtor, orig_mapwin_whole_dtor(o), mapwin_whole_dtor(o))
TWIN_RET(mapwin_scalar_dtor, orig_mapwin_scalar_dtor(AT(0x21a6c), 0), mapwin_scalar_dtor(AT(0x21a6c), 0))
TWIN_RET(mapwin_thunk, orig_mapwin_thunk(AT(0x21a6c), 0), mapwin_thunk(AT(0x21a6c), 0))
TWIN_FN(popupwin_dtor, orig_popupwin_dtor(o), popupwin_dtor(o))
TWIN_RET(popupwin_scalar_dtor, orig_popupwin_scalar_dtor(o, 0), popupwin_scalar_dtor(o, 0))
TWIN_RET(popupwin_thunk_buf, orig_popupwin_thunk_buf(AT(0x444), 0), popupwin_thunk_buf(AT(0x444), 0))
TWIN_RET(popupwin_thunk_win, orig_popupwin_thunk_win(AT(0x537c), 0), popupwin_thunk_win(AT(0x537c), 0))
TWIN_RET(popupwin_thunk_winbuf, orig_popupwin_thunk_winbuf(AT(0x57c0), 0), popupwin_thunk_winbuf(AT(0x57c0), 0))
TWIN_FN(credits_dtor, orig_credits_dtor(o), credits_dtor(o))
TWIN_RET(credits_scalar_dtor, orig_credits_scalar_dtor(o, 0), credits_scalar_dtor(o, 0))
TWIN_FN(datalink_dtor, orig_datalink_dtor(o), datalink_dtor(o))
TWIN_RET(datalink_scalar_dtor, orig_datalink_scalar_dtor(o, 0), datalink_scalar_dtor(o, 0))
TWIN_RET(datalink_thunk_buf, orig_datalink_thunk_buf(AT(0x444), 0), datalink_thunk_buf(AT(0x444), 0))
TWIN_FN(diplowin_dtor, orig_diplowin_dtor(o), diplowin_dtor(o))
TWIN_RET(diplowin_scalar_dtor, orig_diplowin_scalar_dtor(o, 0), diplowin_scalar_dtor(o, 0))
TWIN_RET(diplowin_ctor, orig_diplowin_ctor(o), diplowin_ctor(o))
TWIN_RET(dlglist_ctor, orig_dlglist_ctor(o, 1), dlglist_ctor(o, 1))
TWIN_FN(spriteset_dtor, orig_spriteset_dtor(o), spriteset_dtor(o))
TWIN_RET(spriteset_ctor, orig_spriteset_ctor(o), spriteset_ctor(o))
TWIN_FN(numdlg_dtor, orig_numdlg_dtor(o), numdlg_dtor(o))
TWIN_RET(numdlg_scalar_dtor, orig_numdlg_scalar_dtor(o, 0), numdlg_scalar_dtor(o, 0))
TWIN_RET(numdlg_thunk_buf, orig_numdlg_thunk_buf(AT(0x444), 0), numdlg_thunk_buf(AT(0x444), 0))
TWIN_FN(maininterface_dtor, orig_maininterface_dtor(o), maininterface_dtor(o))
TWIN_RET(maininterface_scalar_dtor, orig_maininterface_scalar_dtor(o, 0), maininterface_scalar_dtor(o, 0))
TWIN_RET(maininterface_thunk_buf, orig_maininterface_thunk_buf(AT(0x444), 0), maininterface_thunk_buf(AT(0x444), 0))
TWIN_FN(flic_member_dtor, orig_flic_member_dtor(AT(0x22f88)), flic_member_dtor(AT(0x22f88)))
TWIN_FN(group_elem_dtor, orig_group_elem_dtor(AT(0x1e878)), group_elem_dtor(AT(0x1e878)))
TWIN_FN(interlude_dtor, orig_interlude_dtor(o), interlude_dtor(o))
TWIN_RET(interlude_scalar_dtor, orig_interlude_scalar_dtor(o, 0), interlude_scalar_dtor(o, 0))
TWIN_RET(interlude_thunk_buf, orig_interlude_thunk_buf(AT(0x444), 0), interlude_thunk_buf(AT(0x444), 0))
TWIN_FN(multiwin_dtor, orig_multiwin_dtor(o), multiwin_dtor(o))
TWIN_RET(multiwin_scalar_dtor, orig_multiwin_scalar_dtor(o, 0), multiwin_scalar_dtor(o, 0))
TWIN_RET(multiwin_ctor, orig_multiwin_ctor(o), multiwin_ctor(o))
TWIN_FN(netmsg_dtor, orig_netmsg_dtor(o), netmsg_dtor(o))
TWIN_RET(netmsg_scalar_dtor, orig_netmsg_scalar_dtor(o, 0), netmsg_scalar_dtor(o, 0))
// The forwards: the widget's GraphicWin part given a stand-in vtable whose two slots record what they were given.
static uint32_t fwd_log[4];
static void UL_THIS fwd_c0(void *p, uint32_t a, uint32_t b) { fwd_log[0] = (uint32_t)(uintptr_t)p, fwd_log[1] = 0xc0, fwd_log[2] = a, fwd_log[3] = b; }
static void UL_THIS fwd_c4(void *p, uint32_t a, uint32_t b) { fwd_log[0] = (uint32_t)(uintptr_t)p, fwd_log[1] = 0xc4, fwd_log[2] = a, fwd_log[3] = b; }
static void *fwd_vtable[0x100 / 4];
static uint32_t fwd_run(void *o, int which, int ours) {
    uint8_t *part = (uint8_t *)o + 0x21d0 + vbt((uint8_t *)o + 0x21d0, 1);
    void *saved = *(void **)part;
    fwd_vtable[0xc0 / 4] = (void *)fwd_c0, fwd_vtable[0xc4 / 4] = (void *)fwd_c4;
    *(void **)part = fwd_vtable;
    memset(fwd_log, 0, sizeof fwd_log);
    uint32_t a = 0x1234 + which, b = 0x5678;
    if (which) (ours ? basepop_forward_c4 : orig_basepop_forward_c4)(o, a, b);
    else (ours ? basepop_forward_c0 : orig_basepop_forward_c0)(o, a, b);
    *(void **)part = saved;
    // (the part's address as an offset into its object, so that the two twins' answers compare)
    return (fwd_log[0] - (uint32_t)(uintptr_t)o) * 31 + fwd_log[1] * 7 + fwd_log[2] * 3 + fwd_log[3];
}
TWIN_RET(basepop_forward_c0, fwd_run(o, 0, 0), fwd_run(o, 0, 1))
TWIN_RET(basepop_forward_c4, fwd_run(o, 1, 0), fwd_run(o, 1, 1))
TWIN_RET(basepop_scalar_dtor, orig_basepop_scalar_dtor(o, 0), basepop_scalar_dtor(o, 0))
TWIN_FN(radio_parts_dtor, orig_radio_parts_dtor(AT(0x21d0 + 0x44 + 0x18)), radio_parts_dtor(AT(0x21d0 + 0x44 + 0x18)))
TWIN_RET(mapwin_ctor, orig_mapwin_ctor(o, 1), mapwin_ctor(o, 1))
// (as a part: the GraphicWin built and the table pointer set first, as the outer class's constructor does)
static uint8_t *mapwin_as_part(uint8_t *o) {
    U32(o, 0) = game_va(0x66c870);
    m0(0x5d4cf0, o + 0x21a6c);
    return o;
}
TWIN_RET(mapwin_ctor_part, orig_mapwin_ctor(mapwin_as_part(o), 0), mapwin_ctor(mapwin_as_part(o), 0))
#undef AT
static void after_mapwin(void *o) { orig_mapwin_whole_dtor(o); }
static void after_diplowin(void *o) { orig_diplowin_dtor(o); }
static void after_spriteset(void *o) { orig_spriteset_dtor(o); }
static void after_multiwin(void *o) { orig_multiwin_dtor(o); }

static const struct twin_class mapwin_class = {"MapWin", 0x22480, 0x4626e0, 1, NULL, NULL};
static const struct twin_class mapwin_raw = {"MapWin ctor", 0x22480, 0, 0, NULL, NULL};
static const struct twin_class popupwin_class = {"PopupWin", 0x631c, 0x4048a0, 0, popup_slots, popup_lists, 0, {0}, 0x5f8800, 0x537c};
static const struct twin_class credits_class = {"Credits", 0x2d6c, 0x428780, 0, NULL, NULL};
// (a flic player's Palette keeps a GDI palette's handle 0x9bc into the player; NumDlg's Palette has it 0x400 in)
static const uint32_t datalink_slots[] = {0xa28 + 0x9bc, 0};
static const uint32_t datalink_scribble[] = {0xf594, 0x94, 0, 0};
static const struct twin_class datalink_class = {"Datalinks", 0x1b400, 0x428fc0, 0, datalink_slots, NULL, .scribble = datalink_scribble};
static const struct twin_class diplowin_class = {"DiploWin", 0xe5f0, 0x444fc0, 0, NULL, NULL};
static const struct twin_class diplowin_raw = {"DiploWin ctor", 0xe5f0, 0, 0, NULL, NULL};
static const struct twin_class dlglist_raw = {"list ctor", 0x30, 0, 0, NULL, NULL};
static const uint32_t spriteset_sprites[] = {0, 0x25, 0, 0};
static const struct twin_class spriteset_class = {"SpriteSet", 0x65c, 0x455f10, 0, NULL, NULL, .sprites = spriteset_sprites};
static const struct twin_class spriteset_raw = {"SpriteSet ctor", 0x65c, 0, 0, NULL, NULL};
static const uint32_t numdlg_slots[] = {0xa68 + 0x400, 0};
static const struct twin_class numdlg_class = {"NumDlg", 0x51b0, 0x5c8da0, 0, numdlg_slots, NULL};
static const uint32_t maininterface_slots[] = {0x22f88 + 0x9bc, 0x22f88 + 0xae4 + 0x9bc, 0x24550 + 0x9bc, 0};
static const uint32_t maininterface_scribble[] = {0x1e878, 4 * 0x94, 0, 0};
static const uint32_t maininterface_sprites[] = {0x216f4, 4, 0x217a4, 4, 0x21854, 2, 0x218ac, 2, 0x21904, 0xa, 0x21abc, 0xa,
                                                 0x21c74, 6, 0x21d7c, 3, 0x21e00, 0x4b, 0x22ae4, 0x12, 0x22dfc, 1, 0x22e28, 6,
                                                 0x22f30, 2, 0, 0};
static const struct twin_class maininterface_class = {"MainInterface", 0x25090, 0x45ef10, 0, maininterface_slots, NULL,
                                                      .scribble = maininterface_scribble, .sprites = maininterface_sprites};
// (for the checks of one member, whose Sprites are not taken apart)
static const struct twin_class maininterface_bare = {"MainInterface", 0x25090, 0x45ef10, 0, maininterface_slots, NULL,
                                                     .scribble = maininterface_scribble};
static const uint32_t interlude_slots[] = {0xa24 + 8, 0xa24 + 0xc, 0};
static const uint32_t interlude_lists[] = {0xa24, 0};
static const struct twin_class interlude_class = {"Interlude", 0xfdc, 0x45f200, 0, interlude_slots, interlude_lists};
static const uint32_t multiwin_sprites[] = {0xfdc, 8, 0x116c, 2, 0, 0};
static const struct twin_class multiwin_class = {"MultiWin", 0x28b8, 0x47a590, 0, NULL, NULL, .sprites = multiwin_sprites};
static const struct twin_class multiwin_raw = {"MultiWin ctor", 0x28b8, 0, 0, NULL, NULL};
static const struct twin_class netmsg_class = {"NetMsg", 0x53b4, 0x47acf0, 0, popup_slots, popup_lists, 3, {0x1000, 8, 0}};

static const struct twin_class basewin_class = {"BaseWin", 0x47838, 0x408490, 0, NULL, NULL};
static const struct twin_class filebox_class = {"FileBox", 0x6058, 0x407350, 0, NULL, NULL};
// (the two flics' Palettes keep a GDI palette's handle, 0x400 in)
static const uint32_t diplopop_slots[] = {0xae8 + 0x5bc + 0x400, 0x15cc + 0x5bc + 0x400, 0};
static const struct twin_class diplopop_class = {"DiploPop", 0x433c, 0x43eff0, 0, diplopop_slots, NULL};
static const struct twin_class messagewin_class = {"MessageWin", 0x3758, 0x472190, 0, NULL, NULL};

struct twin_case {
    struct hook_stats *s;
    const struct twin_class *c;
    twin_fn o, n;
    void (*after)(void *);
};
#define CASE(cls, name) {&stats_##name, &cls, twin_orig_##name, twin_ours_##name, NULL}
#define CASE_CTOR(cls, name, after) {&stats_##name, &cls, twin_orig_##name, twin_ours_##name, after}
#define CASES_WIN(cls, name) CASE(cls, name##_dtor), CASE(cls, name##_scalar_dtor), CASE(cls, name##_operator_delete)


static void uilife_sweep(void) {
    if (!twins_room(0x60000)) return;
    int sweeping = hooks_sweeping;
    hooks_sweeping = 1;
    for (int round = 0; round < 4; round++) {
        uint8_t fill = (uint8_t)(round * 0x55 + 0x21);  // (its low two bits: the nodes in each list)
        // The Popup and its parts: each part's check on a Popup the constructor made, the rest left to the original's
        // own destructor after it.
        twin_build(&popup_class, fill);
        twin_check(&stats_popup_dtor, &popup_class, twin_orig_popup_dtor, twin_ours_popup_dtor, NULL);
        twin_build(&popup_class, fill);
        twin_check(&stats_popup_scalar_dtor, &popup_class, twin_orig_popup_scalar_dtor, twin_ours_popup_scalar_dtor, NULL);
        static const struct {
            struct hook_stats *s;
            twin_fn o, n;
        } parts[] = {
            {&stats_widget_parts_dtor, twin_orig_widget_parts_dtor, twin_ours_widget_parts_dtor},
            {&stats_dlglist_dtor, twin_orig_dlglist_dtor, twin_ours_dlglist_dtor},
            {&stats_dlglist_owner_dtor, twin_orig_dlglist_owner_dtor, twin_ours_dlglist_owner_dtor},
            {&stats_dlglist_scalar_dtor, twin_orig_dlglist_scalar_dtor, twin_ours_dlglist_scalar_dtor},
            {&stats_sprite_elem_dtor, twin_orig_sprite_elem_dtor, twin_ours_sprite_elem_dtor},
        };
        for (unsigned k = 0; k < sizeof parts / sizeof parts[0]; k++) {
            twin_build(&popup_class, fill);
            twin_check(parts[k].s, &popup_class, parts[k].o, parts[k].n, NULL);
        }
        static const struct twin_case screens[] = {
            CASES_WIN(basewin_class, basewin), CASES_WIN(filebox_class, filebox), CASES_WIN(diplopop_class, diplopop),
            CASE(messagewin_class, messagewin_dtor),
            CASE(popup_class, widget_dtor), CASE(popup_class, widget_scalar_dtor), CASE(popup_class, widget_thunk_win),
            CASE(popup_class, widget_thunk_buf), CASE(popup_class, widget_thunk_dlg),
            CASE(mapwin_class, mapwin_dtor), CASE(mapwin_class, mapwin_whole_dtor), CASE(mapwin_class, mapwin_scalar_dtor),
            CASE(mapwin_class, mapwin_thunk), CASE_CTOR(mapwin_raw, mapwin_ctor, after_mapwin),
            {&stats_mapwin_ctor, &mapwin_raw, twin_orig_mapwin_ctor_part, twin_ours_mapwin_ctor_part, after_mapwin},
            CASE(popup_class, basepop_forward_c0), CASE(popup_class, basepop_forward_c4),
            CASE(popup_class, basepop_scalar_dtor), CASE(popup_class, radio_parts_dtor),
            CASE(popupwin_class, popupwin_dtor), CASE(popupwin_class, popupwin_scalar_dtor),
            CASE(popupwin_class, popupwin_thunk_buf), CASE(popupwin_class, popupwin_thunk_win),
            CASE(popupwin_class, popupwin_thunk_winbuf),
            CASE(credits_class, credits_dtor), CASE(credits_class, credits_scalar_dtor),
            CASE(datalink_class, datalink_dtor), CASE(datalink_class, datalink_scalar_dtor),
            CASE(datalink_class, datalink_thunk_buf),
            CASE(diplowin_class, diplowin_dtor), CASE(diplowin_class, diplowin_scalar_dtor),
            CASE_CTOR(diplowin_raw, diplowin_ctor, after_diplowin), CASE_CTOR(dlglist_raw, dlglist_ctor, NULL),
            CASE(spriteset_class, spriteset_dtor), CASE_CTOR(spriteset_raw, spriteset_ctor, after_spriteset),
            CASE(numdlg_class, numdlg_dtor), CASE(numdlg_class, numdlg_scalar_dtor), CASE(numdlg_class, numdlg_thunk_buf),
            CASE(maininterface_class, maininterface_dtor), CASE(maininterface_class, maininterface_scalar_dtor),
            CASE(maininterface_class, maininterface_thunk_buf), CASE(maininterface_bare, flic_member_dtor),
            CASE(maininterface_bare, group_elem_dtor),
            CASE(interlude_class, interlude_dtor), CASE(interlude_class, interlude_scalar_dtor),
            CASE(interlude_class, interlude_thunk_buf),
            CASE(multiwin_class, multiwin_dtor), CASE(multiwin_class, multiwin_scalar_dtor),
            CASE_CTOR(multiwin_raw, multiwin_ctor, after_multiwin),
            CASE(netmsg_class, netmsg_dtor), CASE(netmsg_class, netmsg_scalar_dtor),
        };
        for (unsigned k = 0; k < sizeof screens / sizeof screens[0]; k++) {
            twin_build(screens[k].c, fill);
            twin_check(screens[k].s, screens[k].c, screens[k].o, screens[k].n, screens[k].after);
        }
    }
    hooks_sweeping = sweeping;
}

// ---- Hooks ----------------------------------------------------------------------------------------------------------

#define SEH_ENTRY(lo, hi) 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, lo, hi, 0x65, 0x00  // push ebp; mov ebp, esp; push -1; push handler
static const struct hook uilife_hooks[] = {
    HOOK(0x4066c0, dlglist_dtor, SEH_ENTRY(0x8b, 0x09)),
    HOOK(0x406820, dlglist_owner_dtor, 0x56, 0x8d, 0x71, 0x28, 0x8b, 0xce),  // push esi; lea esi, [ecx+0x28]; mov ecx, esi
    HOOK(0x406670, dlglist_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x57, 0x8d, 0x79, 0xd8),
    HOOK_CALL(0x406850, sprite_elem_dtor, 0xe9, 0xcb, 0xcf, 0x1d, 0x00),  // jmp 0x5e3820
    HOOK(0x406910, widget_parts_dtor, SEH_ENTRY(0xa0, 0x0a)),
    HOOK(0x406c00, popup_dtor, SEH_ENTRY(0x98, 0x0b)),
    HOOK(0x420a70, basewin_dtor, SEH_ENTRY(0x7a, 0x11)),
    HOOK(0x4213d0, basewin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK_CALL(0x421810, basewin_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xb5, 0xfb, 0xff, 0xff),  // sub ecx, 0x444; jmp
    HOOK(0x408170, filebox_dtor, SEH_ENTRY(0x16, 0x0e)),
    HOOK(0x408140, filebox_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK_CALL(0x408390, filebox_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xa5, 0xfd, 0xff, 0xff),
    HOOK(0x440d50, diplopop_dtor, SEH_ENTRY(0x67, 0x48)),
    HOOK(0x440ec0, diplopop_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),
    HOOK_CALL(0x440ef0, diplopop_operator_delete, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0xc5, 0xff, 0xff, 0xff),
    HOOK(0x472020, messagewin_dtor, SEH_ENTRY(0x19, 0x5f)),
    HOOK(0x406bd0, popup_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1),  // push ebp; mov ebp, esp; push esi; mov esi, ecx
#define SCALAR_ENTRY 0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1  // push ebp; mov ebp, esp; push esi; mov esi, ecx
#define SUB_THUNK(a, b, c, d) 0x81, 0xe9, a, b, 0x00, 0x00, 0xe9, c, d, 0xff, 0xff  // sub ecx, k; jmp
    HOOK(0x406af0, widget_dtor, 0x56, 0x8b, 0xf1, 0x57, 0x8d, 0xbe, 0x88, 0x01, 0x00, 0x00),  // push esi; mov esi, ecx; push edi; lea edi, [esi+0x188]
    HOOK(0x407100, widget_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0x78, 0xfe, 0xff, 0xff),  // push ebp; mov ebp, esp; push esi; lea esi, [ecx-0x188]
    HOOK_CALL(0x4070f0, widget_thunk_win, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),  // sub ecx, [ecx-4]; jmp
    HOOK_CALL(0x407280, widget_thunk_buf, 0x2b, 0x89, 0xb8, 0xfb, 0xff, 0xff, 0x81, 0xe9, 0x44, 0x04, 0x00, 0x00, 0xe9, 0x6f, 0xfe, 0xff, 0xff),
    HOOK_CALL(0x4072a0, widget_thunk_dlg, 0x2b, 0x49, 0xfc, 0x81, 0xe9, 0x18, 0x0a, 0x00, 0x00, 0xe9, 0x52, 0xfe, 0xff, 0xff),
    HOOK(0x420f90, mapwin_dtor, SEH_ENTRY(0x46, 0x12)),
    HOOK(0x4210d0, mapwin_whole_dtor, 0x56, 0x8d, 0xb1, 0x6c, 0x1a, 0x02, 0x00),  // push esi; lea esi, [ecx+0x21a6c]
    HOOK(0x421830, mapwin_scalar_dtor, 0x55, 0x8b, 0xec, 0x56, 0x8d, 0xb1, 0x94, 0xe5, 0xfd, 0xff),  // ...; lea esi, [ecx-0x21a6c]
    HOOK_CALL(0x421820, mapwin_thunk, 0x2b, 0x49, 0xfc, 0xe9, 0x08, 0x00, 0x00, 0x00),
    HOOK(0x421400, popupwin_dtor, SEH_ENTRY(0x95, 0x2b)),
    HOOK(0x421640, popupwin_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x421980, popupwin_thunk_buf, SUB_THUNK(0x44, 0x04, 0xb5, 0xfc)),
    HOOK_CALL(0x421990, popupwin_thunk_win, SUB_THUNK(0x7c, 0x53, 0xa5, 0xfc)),
    HOOK_CALL(0x4219a0, popupwin_thunk_winbuf, SUB_THUNK(0xc0, 0x57, 0x95, 0xfc)),
    HOOK(0x428e90, credits_dtor, SEH_ENTRY(0xc6, 0x31)),
    HOOK(0x428e60, credits_scalar_dtor, SCALAR_ENTRY),
    HOOK(0x432290, datalink_dtor, SEH_ENTRY(0x98, 0x33)),
    HOOK(0x432800, datalink_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x432840, datalink_thunk_buf, SUB_THUNK(0x44, 0x04, 0xb5, 0xff)),
    HOOK(0x4327a0, flic_member_dtor, SEH_ENTRY(0x39, 0x34)),
    HOOK_CALL(0x4325b0, group_elem_dtor, 0xe9, 0x3b, 0x92, 0x1f, 0x00),  // jmp 0x62b7f0
    HOOK(0x444db0, diplowin_dtor, SEH_ENTRY(0xe6, 0x49)),
    HOOK(0x445080, diplowin_scalar_dtor, SCALAR_ENTRY),
    HOOK(0x444fc0, diplowin_ctor, SEH_ENTRY(0x3d, 0x4a)),
    HOOK(0x4450b0, dlglist_ctor, 0x55, 0x8b, 0xec, 0x51, 0x8b, 0x55, 0x08),  // push ebp; mov ebp, esp; push ecx; mov edx, [ebp+8]
    HOOK(0x455f10, spriteset_ctor, SEH_ENTRY(0x67, 0x4f)),
    HOOK(0x456010, spriteset_dtor, SEH_ENTRY(0x17, 0x50)),
    HOOK(0x456110, numdlg_dtor, SEH_ENTRY(0x36, 0x52)),
    HOOK(0x456280, numdlg_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x4562b0, numdlg_thunk_buf, SUB_THUNK(0x44, 0x04, 0xc5, 0xff)),
    HOOK(0x45eb80, maininterface_dtor, SEH_ENTRY(0x25, 0x55)),
    HOOK(0x45f1c0, maininterface_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x45f1f0, maininterface_thunk_buf, SUB_THUNK(0x44, 0x04, 0xc5, 0xff)),
    HOOK(0x45f740, interlude_dtor, SEH_ENTRY(0x4f, 0x58)),
    HOOK(0x45f710, interlude_scalar_dtor, SCALAR_ENTRY),
    HOOK_CALL(0x45f910, interlude_thunk_buf, SUB_THUNK(0x44, 0x04, 0xf5, 0xfd)),
    HOOK(0x47a430, multiwin_dtor, SEH_ENTRY(0x04, 0x63)),
    HOOK(0x47a6c0, multiwin_scalar_dtor, SCALAR_ENTRY),
    HOOK(0x47a590, multiwin_ctor, SEH_ENTRY(0xd4, 0x63)),
    HOOK(0x47ada0, netmsg_dtor, SEH_ENTRY(0x45, 0x65)),
    HOOK(0x4626e0, mapwin_ctor, SEH_ENTRY(0x16, 0x59)),
    HOOK(0x406b40, basepop_scalar_dtor, SCALAR_ENTRY),
    HOOK(0x406b70, basepop_forward_c0, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0xd0, 0x21, 0x00, 0x00),  // push ebp; mov ebp, esp; mov eax, [ecx+0x21d0]
    HOOK(0x406ba0, basepop_forward_c4, 0x55, 0x8b, 0xec, 0x8b, 0x81, 0xd0, 0x21, 0x00, 0x00),
    HOOK(0x406a90, radio_parts_dtor, 0x8b, 0xc1, 0x56, 0x8b, 0x50, 0xe8),  // mov eax, ecx; push esi; mov edx, [eax-0x18]
    HOOK(0x47ad70, netmsg_scalar_dtor, SCALAR_ENTRY),
};
// The recorder checks (uirec.c) run after the twins, once a turn.
extern struct hook_module uirec_module;
struct hook_module uilife_module = {"uilife", uilife_hooks, HOOK_COUNT(uilife_hooks), uilife_sweep, &uirec_module, -1};
