#ifndef PYCOPYBOX_CLIPBOARD_X11_H
#define PYCOPYBOX_CLIPBOARD_X11_H

#include "history.h"

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    Atom clipboard;
    Atom targets;
    Atom timestamp;
    Atom utf8_string;
    Atom text;
    Atom text_plain;
    Atom text_plain_utf8;
    Atom incr;
    Atom prop;
} ClipboardAtoms;

typedef struct {
    Display *display;
    Window window;
    ClipboardAtoms atoms;
    ClipboardHistory *history;
    bool verbose;

    /* Currently owned clipboard payload served on SelectionRequest */
    char *owned_data;
    size_t owned_len;
    size_t owned_cap;
    Time owned_time;

    /* Non-blocking selection read / INCR transfer state */
    bool pending_copy;
    Atom requested_target;
    bool incr_active;
    char *incr_buf;
    size_t incr_len;
    size_t incr_cap;
} ClipboardContext;

/** Initialize X11 clipboard context and intern required atoms. */
bool clipboard_init(ClipboardContext *ctx, Display *display, Window window,
                    ClipboardHistory *history, bool verbose);

/** Free all buffers owned by the clipboard context. */
void clipboard_destroy(ClipboardContext *ctx);

/** Initiate an asynchronous non-blocking read of the CLIPBOARD selection. */
void clipboard_request_copy(ClipboardContext *ctx, Time timestamp);

/** Handle SelectionNotify for an in-flight copy request. */
void clipboard_handle_selection_notify(ClipboardContext *ctx,
                                       const XSelectionEvent *ev);

/** Handle PropertyNotify for an in-flight INCR clipboard transfer. */
void clipboard_handle_property_notify(ClipboardContext *ctx,
                                      const XPropertyEvent *ev);

/** Claim CLIPBOARD ownership with the given payload for subsequent pastes. */
bool clipboard_set_owner(ClipboardContext *ctx, const char *data, size_t len,
                         Time timestamp);

/** Serve CLIPBOARD content (TARGETS, TIMESTAMP, UTF-8/text) to requestors. */
void clipboard_handle_selection_request(ClipboardContext *ctx,
                                        const XSelectionRequestEvent *req);

/** Release active owned payload when another application takes CLIPBOARD. */
void clipboard_handle_selection_clear(ClipboardContext *ctx);

#endif /* PYCOPYBOX_CLIPBOARD_X11_H */
