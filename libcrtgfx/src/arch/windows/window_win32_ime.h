/* The Windows system input method (IMM32) adapter behind
 * crtgfx_window_set_text_input(). HWND stays a void* so that only the two
 * Win32 backend files see host types. */
#ifndef CRTGFX_WINDOW_WIN32_IME_H
#define CRTGFX_WINDOW_WIN32_IME_H

#include <stdint.h>

#include "wayland_weston_internal.h"

typedef struct crtgfx_win32_ime crtgfx_win32_ime;

/* Creates *ime on first activation. A null state disables the editor. */
int crtgfx_win32_ime_set_text_input(
    crtgfx_win32_ime** ime, crtgfx_weston_toplevel* toplevel, void* hwnd,
    const crtgfx_text_input_state* state);
/* Called by the window procedure for every message. Returns 1 if it consumed
 * the message (the procedure then returns 0); it may clear flags in *lparam
 * for the default procedure. A null ime, or an inactive one, consumes
 * nothing. */
int crtgfx_win32_ime_message(crtgfx_win32_ime* ime, unsigned int message, intptr_t* lparam);
/* Keyboard focus left the window: cancel any composition. */
void crtgfx_win32_ime_focus_lost(crtgfx_win32_ime* ime);
void crtgfx_win32_ime_destroy(crtgfx_win32_ime* ime);

/* Test seam (tests/windows_text_input_test.c): replaces
 * ImmGetCompositionStringW, so the adapter can be driven by window messages
 * without an input method. Null restores the host function. */
typedef long(__stdcall* crtgfx_win32_ime_reader)(void* himc, unsigned long index, void* buffer, unsigned long size);
void crtgfx_win32_ime_set_reader_for_test(crtgfx_win32_ime_reader reader);

#endif
