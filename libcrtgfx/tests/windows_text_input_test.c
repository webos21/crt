/* The Windows input method adapter (window_win32_ime.c) without an input
 * method: this sends the window the messages the system sends, supplies the
 * composition strings through the adapter's test reader, and checks the
 * CRTGFX_EVENT_TEXT_EDIT batches. It depends on no keyboard layout or input
 * source; a real input method is replayed separately
 * (docs/acceptance/crtui_acceptance.md). */
#include "crtgfx/window.h"

#include "arch/windows/window_win32_ime.h"

#include <stdio.h>
#include <string.h>

__declspec(dllimport) void* __stdcall FindWindowW(const unsigned short* cls, const unsigned short* title);
__declspec(dllimport) intptr_t __stdcall SendMessageW(
    void* window, unsigned int message, uintptr_t wparam, intptr_t lparam);
__declspec(dllimport) int __stdcall GetWindowTextW(void* window, unsigned short* text, int count);

#define WM_KILLFOCUS 0x0008u
#define WM_KEYDOWN 0x0100u
#define WM_CHAR 0x0102u
#define WM_IME_ENDCOMPOSITION 0x010eu
#define WM_IME_COMPOSITION 0x010fu
#define VK_PROCESSKEY 0xe5u
#define GCS_COMPSTR 0x0008u
#define GCS_CURSORPOS 0x0080u
#define GCS_RESULTSTR 0x0800u

static int failures;

#define CHECK(condition, what)                                                  \
  do {                                                                          \
    if (!(condition)) {                                                         \
      fprintf(stderr, "crtgfx_windows_text_input: %s (line %d)\n", what, __LINE__); \
      ++failures;                                                               \
    }                                                                           \
  } while (0)

/* UTF-16 of a UTF-8 literal (C99 has no u"" strings). The buffers rotate, so
 * a few results stay valid at once. */
static const unsigned short* U(const char* text) {
  static unsigned short buffers[8][64];
  static int next;
  unsigned short* out = buffers[next = (next + 1) % 8];
  const unsigned char* in = (const unsigned char*)text;
  int length = 0;
  while (*in != 0) {
    unsigned code = *in++;
    int more = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : code >= 0xc0 ? 1 : 0;
    code &= more == 3 ? 0x07 : more == 2 ? 0x0f : more == 1 ? 0x1f : 0x7f;
    while (more-- > 0) code = (code << 6) | (*in++ & 0x3f);
    if (code >= 0x10000) {
      code -= 0x10000;
      out[length++] = (unsigned short)(0xd800 + (code >> 10));
      code = 0xdc00 + (code & 0x3ff);
    }
    out[length++] = (unsigned short)code;
  }
  out[length] = 0;
  return out;
}

static const unsigned short* fake_result;
static const unsigned short* fake_comp;
static long fake_cursor;

static long __stdcall fake_reader(void* himc, unsigned long index, void* buffer, unsigned long size) {
  const unsigned short* text = index == GCS_RESULTSTR ? fake_result : fake_comp;
  unsigned long bytes = 0;
  (void)himc;
  if (index == GCS_CURSORPOS) return fake_cursor;
  while (text[bytes / 2] != 0) bytes += 2;
  if (bytes > size) return -1;
  memcpy(buffer, text, bytes);
  return (long)bytes;
}

/* One composition message; a null string leaves its flag out. */
static void compose(void* hwnd, const unsigned short* result, const unsigned short* comp, long cursor) {
  intptr_t flags = 0;
  if (result != 0) {
    fake_result = result;
    flags |= GCS_RESULTSTR;
  }
  if (comp != 0) {
    fake_comp = comp;
    fake_cursor = cursor;
    flags |= GCS_COMPSTR | GCS_CURSORPOS;
  }
  SendMessageW(hwnd, WM_IME_COMPOSITION, 0, flags);
}

/* The next event of the given type, or NULL. */
static const crtgfx_event* next_event(crtgfx_window* window, crtgfx_event_type type) {
  static crtgfx_event event;
  for (;;) {
    if (crtgfx_window_poll_event(window, &event) != CRTGFX_OK || event.type == CRTGFX_EVENT_NONE) return 0;
    if (event.type == type) return &event;
  }
}

static const crtgfx_text_edit* next_edit(crtgfx_window* window) {
  const crtgfx_event* event = next_event(window, CRTGFX_EVENT_TEXT_EDIT);
  return event != 0 ? event->data.text_edit : 0;
}

static void drain(crtgfx_window* window) {
  while (next_event(window, CRTGFX_EVENT_NONE) != 0) {
  }
}

#define EXPECT_EDIT(window, preedit, commit, before, after, what)                        \
  do {                                                                                   \
    const crtgfx_text_edit* edit = next_edit(window);                                    \
    CHECK(edit != 0 && strcmp(edit->preedit_utf8, preedit) == 0 &&                       \
              strcmp(edit->commit_utf8, commit) == 0 && edit->delete_before == (before) && \
              edit->delete_after == (after),                                             \
          what);                                                                         \
  } while (0)

static int set_editor(crtgfx_window* window, const char* text, unsigned cursor, unsigned anchor) {
  crtgfx_text_input_state state = {text, cursor, anchor, 10, 20, 2, 16};
  return crtgfx_window_set_text_input(window, &state);
}

int main(void) {
  /* The title checks the UTF-8 to UTF-16 conversion. */
  crtgfx_window_desc desc = {"crtgfx 입력 text input test", 320, 200, 0};
  const unsigned short* wide_title = U("crtgfx 입력 text input test");
  unsigned short title[64];
  crtgfx_window* window = 0;
  const crtgfx_event* event;
  const crtgfx_text_edit* edit;
  void* hwnd;

  if (crtgfx_window_create(&desc, &window) != CRTGFX_OK) {
    fprintf(stderr, "crtgfx_windows_text_input: window create failed\n");
    return 1;
  }
  hwnd = FindWindowW(U("crtgfx_window"), wide_title);
  CHECK(hwnd != 0 && GetWindowTextW(hwnd, title, 64) > 0 && title[7] == 0xc785, "UTF-8 window title");
  if (hwnd == 0) return 1;
  drain(window);
  crtgfx_win32_ime_set_reader_for_test(fake_reader);

  /* WM_CHAR is UTF-16, whatever the host code page is. */
  SendMessageW(hwnd, WM_CHAR, 0xd55c, 1);
  event = next_event(window, CRTGFX_EVENT_TEXT);
  CHECK(event != 0 && strcmp(event->data.text.utf8, "한") == 0, "Hangul WM_CHAR");

  /* Inactive: the adapter reports nothing. */
  compose(hwnd, U("x"), 0, 0);
  CHECK(next_edit(window) == 0, "no edit while inactive");

  /* A Hangul composition after "a" + U+1F600 (5 bytes). */
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80z", 5, 5) == CRTGFX_OK, "activate");
  drain(window);
  compose(hwnd, 0, U("ㅎ"), 1);
  edit = next_edit(window);
  CHECK(edit != 0 && strcmp(edit->preedit_utf8, "ㅎ") == 0 && edit->cursor_begin == 3 && edit->cursor_end == 3,
        "preedit and its caret in bytes");
  /* The Korean input method reports 0: the caret still follows the syllable. */
  compose(hwnd, 0, U("한"), 0);
  edit = next_edit(window);
  CHECK(edit != 0 && strcmp(edit->preedit_utf8, "한") == 0 && edit->cursor_begin == 3 && edit->cursor_end == 3 &&
            edit->delete_before == 0 && edit->delete_after == 0,
        "preedit replaces preedit, caret after the syllable");
  /* Other scripts keep the caret the input method reports. */
  compose(hwnd, 0, U("か"), 0);
  edit = next_edit(window);
  CHECK(edit != 0 && edit->cursor_begin == 0 && edit->cursor_end == 0, "reported caret is kept");
  compose(hwnd, 0, U("한"), 0);
  EXPECT_EDIT(window, "한", "", 0, 0, "back to Hangul");
  /* The application reports its committed text unchanged: keep composing. */
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80z", 5, 5) == CRTGFX_OK && next_edit(window) == 0, "unchanged editor");
  /* Syllable boundary: one message commits and starts the next one. */
  compose(hwnd, U("한"), U("ㄱ"), 1);
  EXPECT_EDIT(window, "ㄱ", "한", 0, 0, "commit and next preedit");
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80한z", 8, 8) == CRTGFX_OK && next_edit(window) == 0,
        "the applied commit does not cancel");
  compose(hwnd, U("글"), 0, 0);
  EXPECT_EDIT(window, "", "글", 0, 0, "commit");
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80한글z", 11, 11) == CRTGFX_OK && next_edit(window) == 0, "after commit");
  compose(hwnd, U("\xf0\x9f\x98\x80"), 0, 0);
  EXPECT_EDIT(window, "", "\xf0\x9f\x98\x80", 0, 0, "surrogate pair");

  /* A selection is removed by the first edit that replaces it. */
  CHECK(set_editor(window, "hello", 4, 1) == CRTGFX_OK, "selection");
  compose(hwnd, 0, U("E"), 1);
  EXPECT_EDIT(window, "E", "", 3, 0, "preedit replaces the selection");
  compose(hwnd, U("EY"), 0, 0);
  EXPECT_EDIT(window, "", "EY", 0, 0, "then commits");
  CHECK(set_editor(window, "hEYo", 3, 3) == CRTGFX_OK && next_edit(window) == 0, "document after the commit");
  CHECK(set_editor(window, "hello", 1, 4) == CRTGFX_OK, "reversed selection");
  compose(hwnd, U("i"), 0, 0);
  EXPECT_EDIT(window, "", "i", 0, 3, "commit replaces a reversed selection");

  /* Keys the input method takes are not reported. */
  SendMessageW(hwnd, WM_KEYDOWN, VK_PROCESSKEY, 1);
  CHECK(next_event(window, CRTGFX_EVENT_KEY_DOWN) == 0, "VK_PROCESSKEY");

  /* A composition ends with its end message, a moved caret, lost focus or a
   * disabled editor. */
  CHECK(set_editor(window, "ab", 2, 2) == CRTGFX_OK, "editor");
  drain(window);
  compose(hwnd, 0, U("하"), 1);
  EXPECT_EDIT(window, "하", "", 0, 0, "preedit");
  SendMessageW(hwnd, WM_IME_ENDCOMPOSITION, 0, 0);
  EXPECT_EDIT(window, "", "", 0, 0, "end without a result cancels");
  SendMessageW(hwnd, WM_IME_ENDCOMPOSITION, 0, 0);
  CHECK(next_edit(window) == 0, "nothing left to cancel");
  compose(hwnd, 0, U("하"), 1);
  EXPECT_EDIT(window, "하", "", 0, 0, "preedit");
  CHECK(set_editor(window, "ab", 1, 1) == CRTGFX_OK, "caret move");
  EXPECT_EDIT(window, "", "", 0, 0, "caret move cancels");
  compose(hwnd, 0, U("하"), 1);
  EXPECT_EDIT(window, "하", "", 0, 0, "preedit");
  SendMessageW(hwnd, WM_KILLFOCUS, 0, 0);
  EXPECT_EDIT(window, "", "", 0, 0, "focus loss cancels");
  compose(hwnd, 0, U("하"), 1);
  EXPECT_EDIT(window, "하", "", 0, 0, "preedit");
  CHECK(crtgfx_window_set_text_input(window, 0) == CRTGFX_OK, "disable");
  EXPECT_EDIT(window, "", "", 0, 0, "disable cancels");

  crtgfx_window_destroy(window);
  if (failures != 0) return 1;
  printf("crtgfx_windows_text_input: ok\n");
  return 0;
}
