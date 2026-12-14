/*
 * Windows system input method adapter (TODO.md SDK-02.1b).
 *
 * Like window_win32.c this includes no host SDK header. imm32.dll is resolved
 * at run time, so programs that link the static crtgfx archive keep their
 * link line.
 *
 * The application owns the real text and reports it with
 * crtgfx_window_set_text_input(). This file keeps a copy and applies each
 * commit to it, so that the report which follows an applied edit matches and
 * does not cancel the next composition.
 *
 * Only while an editor is active:
 *  - a composition change or commit becomes CRTGFX_EVENT_TEXT_EDIT, and the
 *    default composition window and WM_CHAR translation are suppressed;
 *  - a key the input method consumes arrives as VK_PROCESSKEY, which the
 *    window procedure does not report.
 * With no active editor the default Windows behaviour is unchanged.
 */

#include "window_win32_ime.h"

#include <stddef.h>

#define CRTGFX_IME_MAX_BYTES 4000 /* window.h's surrounding/preedit limit */

typedef void* HWND;
typedef void* HIMC;
typedef void* HANDLE;
typedef int BOOL;
typedef unsigned long DWORD;
typedef long LONG;

typedef struct {
  LONG x, y;
} crtgfx_ime_point;
typedef struct {
  LONG left, top, right, bottom;
} crtgfx_ime_rect;
typedef struct {
  DWORD style;
  crtgfx_ime_point position;
  crtgfx_ime_rect area;
} crtgfx_ime_composition_form;
typedef struct {
  DWORD index;
  DWORD style;
  crtgfx_ime_point position;
  crtgfx_ime_rect area;
} crtgfx_ime_candidate_form;

__declspec(dllimport) HANDLE __stdcall GetProcessHeap(void);
__declspec(dllimport) void* __stdcall HeapAlloc(HANDLE heap, DWORD flags, size_t bytes);
__declspec(dllimport) BOOL __stdcall HeapFree(HANDLE heap, DWORD flags, void* memory);
__declspec(dllimport) HANDLE __stdcall LoadLibraryA(const char* name);
__declspec(dllimport) void* __stdcall GetProcAddress(HANDLE module, const char* name);
extern void* memcpy(void* dst, const void* src, size_t size);

#define HEAP_ZERO_MEMORY 0x00000008u
#define WM_IME_STARTCOMPOSITION 0x010du
#define WM_IME_ENDCOMPOSITION 0x010eu
#define WM_IME_COMPOSITION 0x010fu
#define WM_IME_SETCONTEXT 0x0281u
#define GCS_COMPSTR 0x0008u
#define GCS_CURSORPOS 0x0080u
#define GCS_RESULTSTR 0x0800u
#define ISC_SHOWUICOMPOSITIONWINDOW 0x80000000u
#define NI_COMPOSITIONSTR 0x0015u
#define CPS_CANCEL 0x0004u
#define CFS_POINT 0x0002u
#define CFS_EXCLUDE 0x0080u

static struct {
  int loaded;
  HIMC(__stdcall* get_context)(HWND);
  BOOL(__stdcall* release_context)(HWND, HIMC);
  crtgfx_win32_ime_reader get_string;
  BOOL(__stdcall* set_composition_window)(HIMC, crtgfx_ime_composition_form*);
  BOOL(__stdcall* set_candidate_window)(HIMC, crtgfx_ime_candidate_form*);
  BOOL(__stdcall* notify)(HIMC, DWORD, DWORD, DWORD);
} imm;

static crtgfx_win32_ime_reader reader_for_test;

struct crtgfx_win32_ime {
  crtgfx_weston_toplevel* toplevel;
  HWND hwnd;
  int active;
  int composing;
  int cancelling; /* inside ImmNotifyIME: ignore the messages it sends */
  /* The application's editor, in UTF-8 bytes. */
  char surrounding[CRTGFX_IME_MAX_BYTES + 1];
  uint32_t length, cursor, anchor;
  int32_t x, y, width, height;
  /* Working space, not on the stack. */
  uint16_t units[CRTGFX_IME_MAX_BYTES + 1];
  char preedit[CRTGFX_IME_MAX_BYTES + 1];
  char commit[CRTGFX_IME_MAX_BYTES + 1];
  char scratch[CRTGFX_IME_MAX_BYTES + 1];
};

static int load_imm(void) {
  HANDLE module;
  if (imm.loaded) return imm.loaded > 0;
  imm.loaded = -1;
  module = LoadLibraryA("imm32.dll");
  if (module == 0) return 0;
#define LOAD(field, name) \
  *(void**)&imm.field = GetProcAddress(module, name); \
  if (imm.field == 0) return 0
  LOAD(get_context, "ImmGetContext");
  LOAD(release_context, "ImmReleaseContext");
  LOAD(get_string, "ImmGetCompositionStringW");
  LOAD(set_composition_window, "ImmSetCompositionWindow");
  LOAD(set_candidate_window, "ImmSetCandidateWindow");
  LOAD(notify, "ImmNotifyIME");
#undef LOAD
  imm.loaded = 1;
  return 1;
}

void crtgfx_win32_ime_set_reader_for_test(crtgfx_win32_ime_reader reader) {
  reader_for_test = reader;
}

/* UTF-16 to UTF-8. `limit_units` stops early (for a caret offset); an
 * unpaired surrogate is dropped. Returns the byte count, or -1 if it does not
 * fit. */
static int utf8_from_utf16(const uint16_t* units, uint32_t count, uint32_t limit_units, char* out) {
  uint32_t i, bytes = 0;
  for (i = 0; i < count && i < limit_units; ++i) {
    uint32_t code = units[i];
    uint32_t size;
    if (code >= 0xd800u && code <= 0xdbffu) {
      if (i + 1 >= count || units[i + 1] < 0xdc00u || units[i + 1] > 0xdfffu) continue;
      code = 0x10000u + ((code - 0xd800u) << 10) + (units[++i] - 0xdc00u);
    } else if (code >= 0xdc00u && code <= 0xdfffu) {
      continue;
    }
    if (code == 0) continue;
    size = code < 0x80u ? 1u : code < 0x800u ? 2u : code < 0x10000u ? 3u : 4u;
    if (bytes + size > CRTGFX_IME_MAX_BYTES) return -1;
    if (out != 0) {
      if (size == 1) {
        out[bytes] = (char)code;
      } else {
        uint32_t j;
        for (j = size - 1; j > 0; --j) {
          out[bytes + j] = (char)(0x80u | (code & 0x3fu));
          code >>= 6;
        }
        out[bytes] = (char)((size == 2 ? 0xc0u : size == 3 ? 0xe0u : 0xf0u) | code);
      }
    }
    bytes += size;
  }
  if (out != 0) out[bytes] = '\0';
  return (int)bytes;
}

/* One composition string from the input method as UTF-16 in ime->units;
 * returns the unit count. */
static uint32_t read_units(struct crtgfx_win32_ime* ime, HIMC context, DWORD index) {
  crtgfx_win32_ime_reader read = reader_for_test != 0 ? reader_for_test : imm.get_string;
  LONG bytes = read(context, index, ime->units, CRTGFX_IME_MAX_BYTES * sizeof(uint16_t));
  if (bytes <= 0 || bytes > (LONG)(CRTGFX_IME_MAX_BYTES * sizeof(uint16_t))) return 0;
  return (uint32_t)bytes / sizeof(uint16_t);
}

static void note_edit(struct crtgfx_win32_ime* ime, const crtgfx_text_edit* edit) {
  crtgfx_event event = {0};
  event.type = CRTGFX_EVENT_TEXT_EDIT;
  event.data.text_edit = edit;
  crtgfx_weston_toplevel_note_event(ime->toplevel, &event);
}

/* Apply one edit to our copy of the editor, as the application is about to. */
static void replace_surrounding(
    struct crtgfx_win32_ime* ime, uint32_t start, uint32_t end, const char* insert, uint32_t insert_length) {
  uint32_t tail = ime->length - end;
  if (start + insert_length + tail > CRTGFX_IME_MAX_BYTES) insert_length = 0;
  memcpy(ime->scratch, ime->surrounding, start);
  memcpy(ime->scratch + start, insert, insert_length);
  memcpy(ime->scratch + start + insert_length, ime->surrounding + end, tail);
  ime->length = start + insert_length + tail;
  ime->scratch[ime->length] = '\0';
  memcpy(ime->surrounding, ime->scratch, ime->length + 1);
  ime->cursor = ime->anchor = start + insert_length;
}

static void send_edit(struct crtgfx_win32_ime* ime, int32_t caret) {
  crtgfx_text_edit edit = {0};
  uint32_t commit_length = 0;
  int composing = ime->preedit[0] != '\0';

  while (ime->commit[commit_length] != '\0') ++commit_length;
  if (!composing && commit_length == 0 && !ime->composing) return;
  /* The first edit of a composition replaces the selection. */
  if (!ime->composing && ime->cursor != ime->anchor) {
    if (ime->anchor < ime->cursor) edit.delete_before = ime->cursor - ime->anchor;
    else edit.delete_after = ime->anchor - ime->cursor;
  }
  edit.preedit_utf8 = ime->preedit;
  edit.commit_utf8 = ime->commit;
  edit.cursor_begin = edit.cursor_end = caret;
  ime->composing = composing;
  note_edit(ime, &edit);
  replace_surrounding(
      ime, ime->cursor - edit.delete_before, ime->cursor + edit.delete_after, ime->commit, commit_length);
}

/* Korean composes one syllable in place and reports the caret before it, to be
 * drawn as a block over the character. An application draws an insertion bar,
 * which belongs after the syllable, as on Linux and macOS. */
static int is_hangul(uint16_t unit) {
  return (unit >= 0x1100u && unit <= 0x11ffu) || /* jamo */
         (unit >= 0x3130u && unit <= 0x318fu) || /* compatibility jamo */
         (unit >= 0xac00u && unit <= 0xd7a3u);   /* syllables */
}

static void composition_changed(struct crtgfx_win32_ime* ime, unsigned long flags) {
  HIMC context = imm.get_context(ime->hwnd);
  uint32_t count;
  int32_t caret = 0;

  if (context == 0 && reader_for_test == 0) return;
  ime->preedit[0] = ime->commit[0] = '\0';
  if ((flags & GCS_RESULTSTR) != 0) {
    count = read_units(ime, context, GCS_RESULTSTR);
    if (utf8_from_utf16(ime->units, count, count, ime->commit) < 0) ime->commit[0] = '\0';
  }
  if ((flags & GCS_COMPSTR) != 0) {
    LONG position = (reader_for_test != 0 ? reader_for_test : imm.get_string)(context, GCS_CURSORPOS, 0, 0);
    count = read_units(ime, context, GCS_COMPSTR);
    if (utf8_from_utf16(ime->units, count, count, ime->preedit) < 0) ime->preedit[0] = '\0';
    if (ime->preedit[0] != '\0') {
      uint32_t units = position < 0 || (count == 1 && is_hangul(ime->units[0])) ? count : (uint32_t)position;
      caret = utf8_from_utf16(ime->units, count, units, 0);
    }
  }
  if (context != 0) imm.release_context(ime->hwnd, context);
  send_edit(ime, caret);
}

static void cancel_composition(struct crtgfx_win32_ime* ime) {
  const crtgfx_text_edit cancel = {0, "", 0, 0, 0, 0};
  crtgfx_text_edit edit = cancel;
  HIMC context;

  if (!ime->composing) return;
  ime->composing = 0;
  context = imm.get_context(ime->hwnd);
  if (context != 0) {
    ime->cancelling = 1;
    imm.notify(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
    ime->cancelling = 0;
    imm.release_context(ime->hwnd, context);
  }
  edit.preedit_utf8 = "";
  note_edit(ime, &edit);
}

/* Where the input method puts its windows: the editor's caret rectangle in
 * client pixels. */
static void place_windows(struct crtgfx_win32_ime* ime) {
  HIMC context = imm.get_context(ime->hwnd);
  crtgfx_ime_composition_form composition = {0};
  crtgfx_ime_candidate_form candidate = {0};

  if (context == 0) return;
  composition.style = CFS_POINT;
  composition.position.x = ime->x;
  composition.position.y = ime->y;
  imm.set_composition_window(context, &composition);
  candidate.style = CFS_EXCLUDE;
  candidate.position.x = ime->x;
  candidate.position.y = ime->y + ime->height;
  candidate.area.left = ime->x;
  candidate.area.top = ime->y;
  candidate.area.right = ime->x + ime->width;
  candidate.area.bottom = ime->y + ime->height;
  imm.set_candidate_window(context, &candidate);
  imm.release_context(ime->hwnd, context);
}

int crtgfx_win32_ime_set_text_input(
    crtgfx_win32_ime** slot, crtgfx_weston_toplevel* toplevel, void* hwnd,
    const crtgfx_text_input_state* state) {
  struct crtgfx_win32_ime* ime = *slot;
  uint32_t length = 0, i;
  int moved;

  if (state == 0) {
    if (ime != 0 && ime->active) {
      cancel_composition(ime);
      ime->active = 0;
    }
    return CRTGFX_OK;
  }
  if (ime == 0) {
    if (!load_imm()) return CRTGFX_ERROR_UNSUPPORTED;
    ime = (struct crtgfx_win32_ime*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ime));
    if (ime == 0) return CRTGFX_ERROR_HOST;
    ime->toplevel = toplevel;
    ime->hwnd = hwnd;
    *slot = ime;
  }
  /* crtgfx_window_set_text_input() already bounded the length. */
  while (state->surrounding_utf8[length] != '\0') ++length;
  if (length > CRTGFX_IME_MAX_BYTES) return CRTGFX_ERROR_INVALID_ARGUMENT;
  moved = !ime->active || length != ime->length || state->cursor != ime->cursor || state->anchor != ime->anchor;
  for (i = 0; !moved && i < length; ++i) moved = state->surrounding_utf8[i] != ime->surrounding[i];
  /* The editor changed under a composition (a click, a program edit). */
  if (moved && ime->active) cancel_composition(ime);
  memcpy(ime->surrounding, state->surrounding_utf8, length + 1);
  ime->length = length;
  ime->cursor = state->cursor;
  ime->anchor = state->anchor;
  if (!ime->active || ime->x != state->x || ime->y != state->y || ime->width != state->width ||
      ime->height != state->height) {
    ime->x = state->x;
    ime->y = state->y;
    ime->width = state->width;
    ime->height = state->height;
    place_windows(ime);
  }
  ime->active = 1;
  return CRTGFX_OK;
}

int crtgfx_win32_ime_message(crtgfx_win32_ime* ime, unsigned int message, intptr_t* lparam) {
  if (ime == 0 || !ime->active) return 0;
  switch (message) {
    case WM_IME_SETCONTEXT:
      /* The application draws the preedit itself; candidates stay. */
      *lparam = (intptr_t)((uintptr_t)*lparam & ~(uintptr_t)ISC_SHOWUICOMPOSITIONWINDOW);
      return 0;
    case WM_IME_STARTCOMPOSITION:
      place_windows(ime);
      return 1;
    case WM_IME_COMPOSITION:
      if (!ime->cancelling) composition_changed(ime, (unsigned long)*lparam);
      return 1;
    case WM_IME_ENDCOMPOSITION:
      /* Ended without a result: drop the preedit. */
      if (!ime->cancelling && ime->composing) {
        ime->preedit[0] = ime->commit[0] = '\0';
        send_edit(ime, 0);
      }
      return 0;
    default:
      return 0;
  }
}

void crtgfx_win32_ime_focus_lost(crtgfx_win32_ime* ime) {
  if (ime != 0 && ime->active) cancel_composition(ime);
}

void crtgfx_win32_ime_destroy(crtgfx_win32_ime* ime) {
  if (ime != 0) HeapFree(GetProcessHeap(), 0, ime);
}
