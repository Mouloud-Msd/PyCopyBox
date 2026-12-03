#include "hotkeys.h"

#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>

static const KeySym PRIMARY_SYMS[HISTORY_CAPACITY] = {
    XK_1, XK_2, XK_3, XK_4, XK_5, XK_6, XK_7, XK_8, XK_9
};

static const KeySym KP_SYMS[HISTORY_CAPACITY] = {
    XK_KP_1, XK_KP_2, XK_KP_3, XK_KP_4, XK_KP_5,
    XK_KP_6, XK_KP_7, XK_KP_8, XK_KP_9
};

/* Grab across all NumLock (Mod2Mask) and CapsLock (LockMask) combinations. */
static const unsigned int LOCK_MASKS[] = {
    0,
    Mod2Mask,
    LockMask,
    Mod2Mask | LockMask
};

static void resolve_keycodes(HotkeyManager *hm, Display *dpy) {
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        hm->key_codes[i] = XKeysymToKeycode(dpy, PRIMARY_SYMS[i]);
        hm->kp_codes[i] = XKeysymToKeycode(dpy, KP_SYMS[i]);
    }
    hm->shift_l = XKeysymToKeycode(dpy, XK_Shift_L);
    hm->insert_key = XKeysymToKeycode(dpy, XK_Insert);
    hm->ctrl_l = XKeysymToKeycode(dpy, XK_Control_L);
    hm->v_key = XKeysymToKeycode(dpy, XK_v);
}

static void grab_code_with_locks(Display *dpy, Window root_win, KeyCode kc) {
    if (kc == 0) {
        return;
    }
    size_t nlocks = sizeof(LOCK_MASKS) / sizeof(LOCK_MASKS[0]);
    for (size_t m = 0; m < nlocks; m++) {
        XGrabKey(dpy, kc, ControlMask | Mod1Mask | LOCK_MASKS[m],
                 root_win, True, GrabModeAsync, GrabModeAsync);
    }
}

static void ungrab_code_with_locks(Display *dpy, Window root_win, KeyCode kc) {
    if (kc == 0) {
        return;
    }
    size_t nlocks = sizeof(LOCK_MASKS) / sizeof(LOCK_MASKS[0]);
    for (size_t m = 0; m < nlocks; m++) {
        XUngrabKey(dpy, kc, ControlMask | Mod1Mask | LOCK_MASKS[m], root_win);
    }
}

static void grab_all(HotkeyManager *hm, Display *dpy) {
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        grab_code_with_locks(dpy, hm->root_win, hm->key_codes[i]);
        if (hm->kp_codes[i] != 0 && hm->kp_codes[i] != hm->key_codes[i]) {
            grab_code_with_locks(dpy, hm->root_win, hm->kp_codes[i]);
        }
    }
}

bool hotkeys_init(HotkeyManager *hm, Display *dpy, Window root_win) {
    if (!hm || !dpy || !root_win) {
        return false;
    }
    memset(hm, 0, sizeof(*hm));
    hm->root_win = root_win;
    resolve_keycodes(hm, dpy);
    grab_all(hm, dpy);
    return true;
}

void hotkeys_ungrab(HotkeyManager *hm, Display *dpy) {
    if (!hm || !dpy || !hm->root_win) {
        return;
    }
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        ungrab_code_with_locks(dpy, hm->root_win, hm->key_codes[i]);
        if (hm->kp_codes[i] != 0 && hm->kp_codes[i] != hm->key_codes[i]) {
            ungrab_code_with_locks(dpy, hm->root_win, hm->kp_codes[i]);
        }
    }
}

void hotkeys_regrab(HotkeyManager *hm, Display *dpy) {
    if (!hm || !dpy) {
        return;
    }
    hotkeys_ungrab(hm, dpy);
    resolve_keycodes(hm, dpy);
    grab_all(hm, dpy);
}

int hotkeys_match(const HotkeyManager *hm, const XKeyEvent *ev) {
    if (!hm || !ev) {
        return -1;
    }
    if ((ev->state & (ControlMask | Mod1Mask)) != (ControlMask | Mod1Mask)) {
        return -1;
    }
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        if ((hm->key_codes[i] != 0 && ev->keycode == hm->key_codes[i]) ||
            (hm->kp_codes[i] != 0 && ev->keycode == hm->kp_codes[i])) {
            return i;
        }
    }
    return -1;
}

static void release_if_down(const X11Ext *ext, Display *dpy,
                            const char keymap[32], KeySym sym) {
    KeyCode kc = XKeysymToKeycode(dpy, sym);
    if (kc != 0 && (keymap[kc >> 3] & (1 << (kc & 7)))) {
        x11_ext_fake_key(ext, dpy, kc, False, CurrentTime);
    }
}

void hotkeys_send_paste(const HotkeyManager *hm, const X11Ext *ext,
                        Display *dpy, PasteMode mode) {
    char keymap[32];
    XQueryKeymap(dpy, keymap);

    static const KeySym mod_syms[] = {
        XK_Control_L, XK_Control_R,
        XK_Alt_L, XK_Alt_R,
        XK_Meta_L, XK_Meta_R,
        XK_Super_L, XK_Super_R,
        XK_Shift_L, XK_Shift_R
    };
    for (size_t i = 0; i < sizeof(mod_syms) / sizeof(mod_syms[0]); i++) {
        release_if_down(ext, dpy, keymap, mod_syms[i]);
    }

    if (mode == PASTE_SHIFT_INSERT && hm->shift_l && hm->insert_key) {
        x11_ext_fake_key(ext, dpy, hm->shift_l, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->insert_key, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->insert_key, False, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->shift_l, False, CurrentTime);
    } else if (mode == PASTE_CTRL_V && hm->ctrl_l && hm->v_key) {
        x11_ext_fake_key(ext, dpy, hm->ctrl_l, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->v_key, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->v_key, False, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->ctrl_l, False, CurrentTime);
    } else if (mode == PASTE_CTRL_SHIFT_V && hm->ctrl_l && hm->shift_l && hm->v_key) {
        x11_ext_fake_key(ext, dpy, hm->ctrl_l, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->shift_l, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->v_key, True, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->v_key, False, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->shift_l, False, CurrentTime);
        x11_ext_fake_key(ext, dpy, hm->ctrl_l, False, CurrentTime);
    }

    XFlush(dpy);
}
