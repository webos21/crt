/* The macOS host window's content view: an NSView that is an
 * NSTextInputClient, so the system input methods can compose into the
 * focused editor (crtgfx_window_set_text_input()). `id` and NSRect stay
 * private to the two Cocoa backend files. */
#ifndef CRTGFX_WINDOW_COCOA_IME_H
#define CRTGFX_WINDOW_COCOA_IME_H

#include "wayland_weston_internal.h"

/* A new, owned (+1) content view of the given size in points, or NULL. */
void* crtgfx_cocoa_ime_view_create(crtgfx_weston_toplevel* toplevel, double width, double height);
/* Detaches the view's state; the view itself stays owned by its window. */
void crtgfx_cocoa_ime_view_detach(void* view);
int crtgfx_cocoa_ime_set_text_input(void* view, const crtgfx_text_input_state* state);
/* Keyboard focus left the window: cancel any composition. */
void crtgfx_cocoa_ime_focus_lost(void* view);
/* Whether the view's -keyDown: owns this key press (an editor is active and
 * it is not a Command shortcut), so the event pump must not report it too. */
int crtgfx_cocoa_ime_owns_key(void* view, unsigned long modifier_flags);

/* Implemented by window_cocoa.c: report an NSEventTypeKeyDown as
 * CRTGFX_EVENT_KEY_DOWN and, for printable characters, CRTGFX_EVENT_TEXT. */
void crtgfx_cocoa_queue_key_down(crtgfx_weston_toplevel* toplevel, void* ns_event);

#endif
