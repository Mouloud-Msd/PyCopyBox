#define _POSIX_C_SOURCE 200809L

#include "clipboard_x11.h"
#include "history.h"
#include "hotkeys.h"
#include "x11_ext.h"

#include <X11/Xlib.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_sig_pipe[2] = {-1, -1};
static volatile sig_atomic_t g_grab_access_error = 0;
static bool g_verbose = false;

static void signal_handler(int sig) {
    (void)sig;
    int saved_errno = errno;
    if (g_sig_pipe[1] >= 0) {
        char byte = 1;
        ssize_t ignored = write(g_sig_pipe[1], &byte, 1);
        (void)ignored;
    }
    errno = saved_errno;
}

static int x11_error_handler(Display *dpy, XErrorEvent *err) {
    if (err->error_code == BadAccess) {
        g_grab_access_error = 1;
    }
    if (g_verbose) {
        char msg[128];
        XGetErrorText(dpy, err->error_code, msg, sizeof(msg));
        fprintf(stderr, "[pycopybox] X11 error (req=%d, code=%d): %s\n",
                err->request_code, err->error_code, msg);
    }
    return 0;
}

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Lightweight pure-C X11 multi-slot clipboard manager.\n\n"
           "Hotkeys:\n"
           "  Ctrl+Alt+1..9          Paste slot 1..9 from clipboard history\n\n"
           "Options:\n"
           "  -p, --paste-mode MODE  Paste keystroke: shift-insert (default),\n"
           "                         ctrl-v, or ctrl-shift-v\n"
           "  -v, --verbose          Enable diagnostic logging\n"
           "  -h, --help             Show this help message\n",
           prog);
}

static bool setup_signal_pipe(void) {
    if (pipe(g_sig_pipe) != 0) {
        perror("pycopybox: pipe");
        return false;
    }
    for (int i = 0; i < 2; i++) {
        int flags = fcntl(g_sig_pipe[i], F_GETFL, 0);
        if (flags >= 0) {
            fcntl(g_sig_pipe[i], F_SETFL, flags | O_NONBLOCK);
        }
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    return true;
}

static void dispatch_xevent(Display *display, const X11Ext *ext,
                            HotkeyManager *hm, ClipboardContext *cb,
                            const ClipboardHistory *history,
                            PasteMode paste_mode, XEvent *ev) {
    if (ev->type == ext->xfixes_event_base + XFixesSelectionNotify) {
        const X11FixesSelectionNotifyEvent *fx =
            (const X11FixesSelectionNotifyEvent *)ev;
        if (fx->subtype == XFixesSetSelectionOwnerNotify &&
            fx->selection == cb->atoms.clipboard &&
            fx->owner != None &&
            fx->owner != cb->window) {
            clipboard_request_copy(cb, fx->selection_timestamp);
        }
        return;
    }

    switch (ev->type) {
    case KeyPress: {
        int slot = hotkeys_match(hm, &ev->xkey);
        if (slot >= 0) {
            const ClipboardItem *item = history_get(history, (size_t)slot);
            if (item) {
                if (g_verbose) {
                    printf("[pycopybox] Paste slot %d (%zu bytes)\n",
                           slot + 1, item->len);
                    fflush(stdout);
                }
                if (clipboard_set_owner(cb, item->data, item->len, ev->xkey.time)) {
                    hotkeys_send_paste(hm, ext, display, paste_mode);
                }
            }
        }
        break;
    }
    case SelectionNotify:
        clipboard_handle_selection_notify(cb, &ev->xselection);
        break;
    case PropertyNotify:
        clipboard_handle_property_notify(cb, &ev->xproperty);
        break;
    case SelectionRequest:
        clipboard_handle_selection_request(cb, &ev->xselectionrequest);
        break;
    case SelectionClear:
        clipboard_handle_selection_clear(cb);
        break;
    case MappingNotify:
        XRefreshKeyboardMapping(&ev->xmapping);
        if (ev->xmapping.request == MappingKeyboard ||
            ev->xmapping.request == MappingModifier) {
            hotkeys_regrab(hm, display);
        }
        break;
    default:
        break;
    }
}

int main(int argc, char *argv[]) {
    PasteMode paste_mode = PASTE_SHIFT_INSERT;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return EXIT_SUCCESS;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            g_verbose = true;
        } else if ((strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--paste-mode") == 0) &&
                   i + 1 < argc) {
            const char *mode_str = argv[++i];
            if (strcmp(mode_str, "shift-insert") == 0) {
                paste_mode = PASTE_SHIFT_INSERT;
            } else if (strcmp(mode_str, "ctrl-v") == 0) {
                paste_mode = PASTE_CTRL_V;
            } else if (strcmp(mode_str, "ctrl-shift-v") == 0) {
                paste_mode = PASTE_CTRL_SHIFT_V;
            } else {
                fprintf(stderr, "pycopybox: unknown paste mode '%s'\n", mode_str);
                return EXIT_FAILURE;
            }
        } else {
            fprintf(stderr, "pycopybox: unknown option '%s'\n", argv[i]);
            print_usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (!setup_signal_pipe()) {
        return EXIT_FAILURE;
    }

    Display *display = XOpenDisplay(NULL);
    if (!display) {
        fprintf(stderr, "pycopybox: cannot open X display (is DISPLAY set?)\n");
        close(g_sig_pipe[0]);
        close(g_sig_pipe[1]);
        return EXIT_FAILURE;
    }

    XSetErrorHandler(x11_error_handler);

    X11Ext ext;
    if (!x11_ext_init(&ext, display)) {
        XCloseDisplay(display);
        close(g_sig_pipe[0]);
        close(g_sig_pipe[1]);
        return EXIT_FAILURE;
    }

    Window root_win = DefaultRootWindow(display);
    Window owner_win = XCreateSimpleWindow(display, root_win, -1, -1, 1, 1, 0, 0, 0);
    XSelectInput(display, owner_win, PropertyChangeMask);

    ClipboardHistory history;
    history_init(&history);

    ClipboardContext cb;
    clipboard_init(&cb, display, owner_win, &history, g_verbose);

    x11_ext_select_selection(&ext, display, root_win, cb.atoms.clipboard,
                             XFixesSetSelectionOwnerNotifyMask);

    HotkeyManager hm;
    hotkeys_init(&hm, display, root_win);
    XSync(display, False);

    if (g_grab_access_error) {
        fprintf(stderr,
                "pycopybox: warning: another application already grabbed one or "
                "more Ctrl+Alt+1..9 shortcuts\n");
    }

    /* Seed slot 1 with any pre-existing CLIPBOARD content at startup. */
    if (XGetSelectionOwner(display, cb.atoms.clipboard) != None) {
        clipboard_request_copy(&cb, CurrentTime);
    }

    if (g_verbose) {
        printf("[pycopybox] Running (Ctrl+Alt+1..9 ready)\n");
        fflush(stdout);
    }

    struct pollfd fds[2];
    fds[0].fd = ConnectionNumber(display);
    fds[0].events = POLLIN;
    fds[1].fd = g_sig_pipe[0];
    fds[1].events = POLLIN;

    bool running = true;
    while (running) {
        while (XPending(display) > 0) {
            XEvent ev;
            XNextEvent(display, &ev);
            dispatch_xevent(display, &ext, &hm, &cb, &history, paste_mode, &ev);
        }
        XFlush(display);

        int rc = poll(fds, 2, -1);
        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("pycopybox: poll");
            break;
        }
        if (fds[1].revents & POLLIN) {
            running = false;
        }
        if (fds[0].revents & (POLLERR | POLLHUP)) {
            running = false;
        }
    }

    if (g_verbose) {
        printf("\n[pycopybox] Shutting down cleanly.\n");
    }

    hotkeys_ungrab(&hm, display);
    clipboard_destroy(&cb);
    history_free(&history);
    XDestroyWindow(display, owner_win);
    XCloseDisplay(display);
    x11_ext_close(&ext);
    close(g_sig_pipe[0]);
    close(g_sig_pipe[1]);

    return EXIT_SUCCESS;
}
