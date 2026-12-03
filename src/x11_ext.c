#include "x11_ext.h"

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static void *open_first_available(const char *primary, const char *fallback) {
    void *h = dlopen(primary, RTLD_LAZY);
    if (!h && fallback) {
        h = dlopen(fallback, RTLD_LAZY);
    }
    return h;
}

static bool load_symbol(void *handle, const char *name, void **out_fn) {
    dlerror();
    void *sym = dlsym(handle, name);
    const char *err = dlerror();
    if (err || !sym) {
        fprintf(stderr, "pycopybox: failed to resolve %s: %s\n",
                name, err ? err : "symbol not found");
        return false;
    }
    *out_fn = sym;
    return true;
}

bool x11_ext_init(X11Ext *ext, Display *display) {
    if (!ext || !display) {
        return false;
    }
    memset(ext, 0, sizeof(*ext));

    ext->xfixes_handle = open_first_available("libXfixes.so.3", "libXfixes.so");
    if (!ext->xfixes_handle) {
        fprintf(stderr, "pycopybox: unable to load libXfixes (%s)\n", dlerror());
        return false;
    }

    ext->xtst_handle = open_first_available("libXtst.so.6", "libXtst.so");
    if (!ext->xtst_handle) {
        fprintf(stderr, "pycopybox: unable to load libXtst (%s)\n", dlerror());
        x11_ext_close(ext);
        return false;
    }

    if (!load_symbol(ext->xfixes_handle, "XFixesQueryExtension",
                     (void **)&ext->fixes_query_extension) ||
        !load_symbol(ext->xfixes_handle, "XFixesQueryVersion",
                     (void **)&ext->fixes_query_version) ||
        !load_symbol(ext->xfixes_handle, "XFixesSelectSelectionInput",
                     (void **)&ext->fixes_select_selection_input) ||
        !load_symbol(ext->xtst_handle, "XTestQueryExtension",
                     (void **)&ext->test_query_extension) ||
        !load_symbol(ext->xtst_handle, "XTestFakeKeyEvent",
                     (void **)&ext->test_fake_key_event)) {
        x11_ext_close(ext);
        return false;
    }

    if (!ext->fixes_query_extension(display, &ext->xfixes_event_base,
                                    &ext->xfixes_error_base)) {
        fprintf(stderr, "pycopybox: XFixes extension not supported by X server\n");
        x11_ext_close(ext);
        return false;
    }

    int fixes_major = 1, fixes_minor = 0;
    ext->fixes_query_version(display, &fixes_major, &fixes_minor);

    int xtst_ev = 0, xtst_err = 0, xtst_major = 0, xtst_minor = 0;
    if (!ext->test_query_extension(display, &xtst_ev, &xtst_err,
                                   &xtst_major, &xtst_minor)) {
        fprintf(stderr, "pycopybox: XTest extension not supported by X server\n");
        x11_ext_close(ext);
        return false;
    }

    return true;
}

void x11_ext_close(X11Ext *ext) {
    if (!ext) {
        return;
    }
    if (ext->xtst_handle) {
        dlclose(ext->xtst_handle);
        ext->xtst_handle = NULL;
    }
    if (ext->xfixes_handle) {
        dlclose(ext->xfixes_handle);
        ext->xfixes_handle = NULL;
    }
}

void x11_ext_select_selection(const X11Ext *ext, Display *display, Window window,
                              Atom selection, unsigned long mask) {
    ext->fixes_select_selection_input(display, window, selection, mask);
}

void x11_ext_fake_key(const X11Ext *ext, Display *display, unsigned int keycode,
                      Bool is_press, unsigned long delay) {
    ext->test_fake_key_event(display, keycode, is_press, delay);
}
