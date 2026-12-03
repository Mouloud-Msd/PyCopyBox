#ifndef PYCOPYBOX_X11_EXT_H
#define PYCOPYBOX_X11_EXT_H

#include <X11/Xlib.h>
#include <X11/extensions/xfixeswire.h>
#include <stdbool.h>

/**
 * ABI-compatible mirror of XFixesSelectionNotifyEvent from <X11/extensions/Xfixes.h>,
 * allowing compilation even when libxfixes-dev headers are not installed.
 */
typedef struct {
    int type;
    unsigned long serial;
    Bool send_event;
    Display *display;
    Window window;
    int subtype;
    Window owner;
    Atom selection;
    Time timestamp;
    Time selection_timestamp;
} X11FixesSelectionNotifyEvent;

typedef struct {
    void *xfixes_handle;
    void *xtst_handle;
    int xfixes_event_base;
    int xfixes_error_base;

    Bool (*fixes_query_extension)(Display *, int *, int *);
    Status (*fixes_query_version)(Display *, int *, int *);
    void (*fixes_select_selection_input)(Display *, Window, Atom, unsigned long);

    Bool (*test_query_extension)(Display *, int *, int *, int *, int *);
    int (*test_fake_key_event)(Display *, unsigned int, Bool, unsigned long);
} X11Ext;

/** Load libXfixes and libXtst symbols and verify server support on display. */
bool x11_ext_init(X11Ext *ext, Display *display);

/** Unload dynamically opened extension libraries. */
void x11_ext_close(X11Ext *ext);

/** Subscribe to XFixes selection notifications on window for selection. */
void x11_ext_select_selection(const X11Ext *ext, Display *display, Window window,
                              Atom selection, unsigned long mask);

/** Synthesize a key press or release via XTest. */
void x11_ext_fake_key(const X11Ext *ext, Display *display, unsigned int keycode,
                      Bool is_press, unsigned long delay);

#endif /* PYCOPYBOX_X11_EXT_H */
