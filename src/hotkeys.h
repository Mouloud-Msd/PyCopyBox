#ifndef PYCOPYBOX_HOTKEYS_H
#define PYCOPYBOX_HOTKEYS_H

#include "history.h"
#include "x11_ext.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef enum {
    PASTE_SHIFT_INSERT = 0,
    PASTE_CTRL_V,
    PASTE_CTRL_SHIFT_V
} PasteMode;

typedef struct {
    Window root_win;
    KeyCode key_codes[HISTORY_CAPACITY];
    KeyCode kp_codes[HISTORY_CAPACITY];
    KeyCode shift_l;
    KeyCode insert_key;
    KeyCode ctrl_l;
    KeyCode v_key;
    bool grab_conflict;
} HotkeyManager;

/** Initialize hotkey mappings and grab Ctrl+Alt+1..9 on root_win. */
bool hotkeys_init(HotkeyManager *hm, Display *dpy, Window root_win);

/** Ungrab all currently registered hotkeys. */
void hotkeys_ungrab(HotkeyManager *hm, Display *dpy);

/** Refresh keycodes and re-grab hotkeys after a keyboard MappingNotify event. */
void hotkeys_regrab(HotkeyManager *hm, Display *dpy);

/**
 * Match a KeyPress event against Ctrl+Alt+1..9 (or Ctrl+Alt+KP_1..9).
 * Returns 0-based slot index (0..8) or -1 if the event is not a hotkey.
 */
int hotkeys_match(const HotkeyManager *hm, const XKeyEvent *ev);

/** Release held hotkey modifiers and simulate the configured paste keystroke. */
void hotkeys_send_paste(const HotkeyManager *hm, const X11Ext *ext,
                        Display *dpy, PasteMode mode);

#endif /* PYCOPYBOX_HOTKEYS_H */
