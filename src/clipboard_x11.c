#include "clipboard_x11.h"

#include <X11/Xatom.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool is_supported_text_target(const ClipboardContext *ctx, Atom target) {
    return target == ctx->atoms.utf8_string ||
           target == XA_STRING ||
           target == ctx->atoms.text ||
           target == ctx->atoms.text_plain ||
           target == ctx->atoms.text_plain_utf8;
}

static bool append_incr_chunk(ClipboardContext *ctx, const unsigned char *data,
                              size_t nbytes) {
    if (nbytes == 0) {
        return true;
    }
    if (ctx->incr_len > HISTORY_MAX_ITEM_BYTES ||
        nbytes > HISTORY_MAX_ITEM_BYTES - ctx->incr_len) {
        return false;
    }
    size_t needed = ctx->incr_len + nbytes;
    if (needed > ctx->incr_cap) {
        size_t new_cap = ctx->incr_cap ? ctx->incr_cap * 2 : 4096;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        if (new_cap > HISTORY_MAX_ITEM_BYTES) {
            new_cap = HISTORY_MAX_ITEM_BYTES;
        }
        char *grown = realloc(ctx->incr_buf, new_cap);
        if (!grown) {
            return false;
        }
        ctx->incr_buf = grown;
        ctx->incr_cap = new_cap;
    }
    memcpy(ctx->incr_buf + ctx->incr_len, data, nbytes);
    ctx->incr_len += nbytes;
    return true;
}

static void record_copied_item(ClipboardContext *ctx, const char *data, size_t len) {
    if (history_add(ctx->history, data, len) && ctx->verbose) {
        printf("[pycopybox] Copied %zu bytes -> slot %zu (count=%zu)\n",
               len, ctx->history->last_idx + 1, ctx->history->count);
        fflush(stdout);
    }
}

bool clipboard_init(ClipboardContext *ctx, Display *display, Window window,
                    ClipboardHistory *history, bool verbose) {
    if (!ctx || !display || !window || !history) {
        return false;
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->display = display;
    ctx->window = window;
    ctx->history = history;
    ctx->verbose = verbose;

    ctx->atoms.clipboard = XInternAtom(display, "CLIPBOARD", False);
    ctx->atoms.targets = XInternAtom(display, "TARGETS", False);
    ctx->atoms.timestamp = XInternAtom(display, "TIMESTAMP", False);
    ctx->atoms.utf8_string = XInternAtom(display, "UTF8_STRING", False);
    ctx->atoms.text = XInternAtom(display, "TEXT", False);
    ctx->atoms.text_plain = XInternAtom(display, "text/plain", False);
    ctx->atoms.text_plain_utf8 = XInternAtom(display, "text/plain;charset=utf-8", False);
    ctx->atoms.incr = XInternAtom(display, "INCR", False);
    ctx->atoms.prop = XInternAtom(display, "PYCOPYBOX_CLIPBOARD_DATA", False);

    return true;
}

void clipboard_destroy(ClipboardContext *ctx) {
    if (!ctx) {
        return;
    }
    free(ctx->owned_data);
    free(ctx->incr_buf);
    memset(ctx, 0, sizeof(*ctx));
}

void clipboard_request_copy(ClipboardContext *ctx, Time timestamp) {
    ctx->incr_active = false;
    ctx->incr_len = 0;
    ctx->pending_copy = true;
    ctx->requested_target = ctx->atoms.utf8_string;

    XDeleteProperty(ctx->display, ctx->window, ctx->atoms.prop);
    XConvertSelection(ctx->display, ctx->atoms.clipboard,
                      ctx->atoms.utf8_string, ctx->atoms.prop,
                      ctx->window, timestamp ? timestamp : CurrentTime);
}

void clipboard_handle_selection_notify(ClipboardContext *ctx,
                                       const XSelectionEvent *ev) {
    if (ev->selection != ctx->atoms.clipboard || ev->requestor != ctx->window) {
        return;
    }

    if (ev->property == None) {
        if (ctx->pending_copy && ctx->requested_target == ctx->atoms.utf8_string) {
            ctx->requested_target = XA_STRING;
            XConvertSelection(ctx->display, ctx->atoms.clipboard, XA_STRING,
                              ctx->atoms.prop, ctx->window,
                              ev->time ? ev->time : CurrentTime);
            return;
        }
        ctx->pending_copy = false;
        return;
    }

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char *prop = NULL;

    int rc = XGetWindowProperty(ctx->display, ctx->window, ev->property,
                                0, (long)(HISTORY_MAX_ITEM_BYTES / 4), True,
                                AnyPropertyType, &actual_type, &actual_format,
                                &nitems, &bytes_after, &prop);
    if (rc != Success) {
        ctx->pending_copy = false;
        return;
    }

    if (actual_type == ctx->atoms.incr) {
        ctx->pending_copy = false;
        ctx->incr_active = true;
        ctx->incr_len = 0;
        if (prop) {
            XFree(prop);
        }
        return;
    }

    if (actual_format == 8 && nitems > 0 && prop != NULL) {
        record_copied_item(ctx, (const char *)prop, (size_t)nitems);
    }

    if (prop) {
        XFree(prop);
    }
    ctx->pending_copy = false;
}

void clipboard_handle_property_notify(ClipboardContext *ctx,
                                      const XPropertyEvent *ev) {
    if (!ctx->incr_active || ev->window != ctx->window ||
        ev->atom != ctx->atoms.prop || ev->state != PropertyNewValue) {
        return;
    }

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char *prop = NULL;

    int rc = XGetWindowProperty(ctx->display, ctx->window, ctx->atoms.prop,
                                0, (long)(HISTORY_MAX_ITEM_BYTES / 4), True,
                                AnyPropertyType, &actual_type, &actual_format,
                                &nitems, &bytes_after, &prop);
    if (rc != Success) {
        ctx->incr_active = false;
        ctx->incr_len = 0;
        return;
    }

    if (nitems == 0) {
        if (ctx->incr_len > 0) {
            record_copied_item(ctx, ctx->incr_buf, ctx->incr_len);
        }
        ctx->incr_active = false;
        ctx->incr_len = 0;
    } else if (actual_format == 8 && prop != NULL) {
        if (!append_incr_chunk(ctx, prop, (size_t)nitems)) {
            ctx->incr_active = false;
            ctx->incr_len = 0;
        }
    }

    if (prop) {
        XFree(prop);
    }
}

bool clipboard_set_owner(ClipboardContext *ctx, const char *data, size_t len,
                         Time timestamp) {
    if (!data || len == 0) {
        return false;
    }
    if (len > ctx->owned_cap) {
        char *buf = realloc(ctx->owned_data, len);
        if (!buf) {
            return false;
        }
        ctx->owned_data = buf;
        ctx->owned_cap = len;
    }
    memcpy(ctx->owned_data, data, len);
    ctx->owned_len = len;
    ctx->owned_time = timestamp;

    Time set_time = timestamp ? timestamp : CurrentTime;
    XSetSelectionOwner(ctx->display, ctx->atoms.clipboard, ctx->window, set_time);
    if (XGetSelectionOwner(ctx->display, ctx->atoms.clipboard) != ctx->window &&
        set_time != CurrentTime) {
        XSetSelectionOwner(ctx->display, ctx->atoms.clipboard, ctx->window, CurrentTime);
    }
    return true;
}

void clipboard_handle_selection_request(ClipboardContext *ctx,
                                        const XSelectionRequestEvent *req) {
    XSelectionEvent resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = SelectionNotify;
    resp.display = req->display;
    resp.requestor = req->requestor;
    resp.selection = req->selection;
    resp.target = req->target;
    resp.time = req->time;
    resp.property = (req->property != None) ? req->property : req->target;

    if (req->selection != ctx->atoms.clipboard ||
        ctx->owned_data == NULL || ctx->owned_len == 0) {
        resp.property = None;
    } else if (req->target == ctx->atoms.targets) {
        Atom supported[] = {
            ctx->atoms.targets,
            ctx->atoms.timestamp,
            ctx->atoms.utf8_string,
            ctx->atoms.text_plain_utf8,
            ctx->atoms.text_plain,
            ctx->atoms.text,
            XA_STRING
        };
        XChangeProperty(req->display, req->requestor, resp.property,
                        XA_ATOM, 32, PropModeReplace,
                        (const unsigned char *)supported,
                        (int)(sizeof(supported) / sizeof(supported[0])));
    } else if (req->target == ctx->atoms.timestamp) {
        unsigned long ts = (unsigned long)ctx->owned_time;
        XChangeProperty(req->display, req->requestor, resp.property,
                        XA_INTEGER, 32, PropModeReplace,
                        (const unsigned char *)&ts, 1);
    } else if (is_supported_text_target(ctx, req->target)) {
        XChangeProperty(req->display, req->requestor, resp.property,
                        req->target, 8, PropModeReplace,
                        (const unsigned char *)ctx->owned_data,
                        (int)ctx->owned_len);
    } else {
        resp.property = None;
    }

    XSendEvent(ctx->display, req->requestor, False, 0, (XEvent *)&resp);
    XFlush(ctx->display);
}

void clipboard_handle_selection_clear(ClipboardContext *ctx) {
    ctx->owned_len = 0;
}
