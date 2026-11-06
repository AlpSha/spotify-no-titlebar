/*
 * cef_noframe (header build) — same shim as cef_noframe.c, but compiled
 * against the CEF C API headers matching the libcef.so Spotify ships, so the
 * compiler computes the struct layout instead of us hardcoding offsets.
 *
 * install.sh fetches the headers for your exact CEF version and builds this
 * file by default; cef_noframe.c (hardcoded offsets) is the offline fallback.
 *
 * Build:  cc -shared -fPIC -O2 -I<cef_binary_dir> cef_noframe_capi.c -o cef-noframe.so -ldl
 *
 * Approach contributed by avosirenfal (GitHub issue #1):
 *   https://github.com/avosirenfal/nixos-spotify-no-titlebar
 *
 * Runtime env vars:
 *   CEF_NOFRAME_DEBUG=1    log what it does to stderr
 *   CEF_NOFRAME_DISABLE=1  passthrough, patch nothing (A/B testing)
 *
 * License: MIT.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "include/capi/views/cef_window_capi.h"
#include "include/capi/views/cef_window_delegate_capi.h"

typedef cef_window_t *(*create_top_level_fn)(cef_window_delegate_t *);

static int CEF_CALLBACK force_frameless(cef_window_delegate_t *self, cef_window_t *window) {
    (void)self; (void)window;
    return 1; /* frameless: CEF draws no title bar */
}

static int CEF_CALLBACK force_no_buttons(cef_window_delegate_t *self, cef_window_t *window) {
    (void)self; (void)window;
    return 0; /* no min/max/close overlay */
}

cef_window_t *cef_window_create_top_level(cef_window_delegate_t *delegate) {
    static create_top_level_fn real = NULL;
    if (!real) {
        real = (create_top_level_fn)dlsym(RTLD_NEXT, "cef_window_create_top_level");
        if (!real) {
            fprintf(stderr, "[cef-noframe] ERROR: original cef_window_create_top_level not found\n");
            return NULL;
        }
    }

    int debug = getenv("CEF_NOFRAME_DEBUG") != NULL;
    const size_t need = offsetof(cef_window_delegate_t, with_standard_window_buttons) + sizeof(void *);

    if (delegate && getenv("CEF_NOFRAME_DISABLE") == NULL) {
        /* The app reports the struct size it was built with; never write past it. */
        if (delegate->base.base.base.size >= need) {
            delegate->is_frameless = force_frameless;
            delegate->with_standard_window_buttons = force_no_buttons;
            if (debug)
                fprintf(stderr, "[cef-noframe] frameless forced (header build, delegate size=%zu)\n",
                        delegate->base.base.base.size);
        } else if (debug) {
            fprintf(stderr, "[cef-noframe] SKIP: delegate size=%zu < required %zu "
                            "(headers don't match Spotify's CEF? re-run install.sh)\n",
                    delegate->base.base.base.size, need);
        }
    } else if (debug) {
        fprintf(stderr, "[cef-noframe] passthrough (disabled or null delegate)\n");
    }
    return real(delegate);
}
