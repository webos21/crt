/* The macOS input method adapter (window_cocoa_ime.c) without an input
 * method: this calls the content view's NSTextInputClient methods the way
 * AppKit does and checks the CRTGFX_EVENT_TEXT_EDIT batches and the document
 * the view reports back. It depends on no keyboard layout or input source; a
 * real input method is replayed separately
 * (docs/acceptance/crtui_acceptance.md). */
#include "crtgfx/window.h"

#include <stdio.h>
#include <string.h>

typedef void* id;
typedef void* SEL;
typedef struct {
  unsigned long location, length;
} range;
typedef struct {
  double x, y, width, height;
} rect;

extern id objc_msgSend(id self, SEL op, ...);
#if defined(__x86_64__)
extern void objc_msgSend_stret(void* out, id self, SEL op, ...);
#endif
extern void* objc_getClass(const char* name);
extern SEL sel_registerName(const char* name);

#define NOT_FOUND (~0UL >> 1)

static int failures;

#define CHECK(condition, what)                                  \
  do {                                                          \
    if (!(condition)) {                                         \
      fprintf(stderr, "crtgfx_macos_text_input: %s\n", what);   \
      ++failures;                                               \
    }                                                           \
  } while (0)

static id op(id self, const char* selector) {
  return ((id(*)(id, SEL))objc_msgSend)(self, sel_registerName(selector));
}

static id string_of(const char* utf8) {
  return ((id(*)(void*, SEL, const char*))objc_msgSend)(
      objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), utf8);
}

static void set_marked(id view, const char* utf8, range selected) {
  range none = {NOT_FOUND, 0};
  ((void (*)(id, SEL, id, range, range))objc_msgSend)(
      view, sel_registerName("setMarkedText:selectedRange:replacementRange:"), string_of(utf8), selected, none);
}

static void insert(id view, const char* utf8, range replacement) {
  ((void (*)(id, SEL, id, range))objc_msgSend)(
      view, sel_registerName("insertText:replacementRange:"), string_of(utf8), replacement);
}

static range query_range(id view, const char* selector) {
  return ((range(*)(id, SEL))objc_msgSend)(view, sel_registerName(selector));
}

static int has_marked(id view) {
  return ((signed char (*)(id, SEL))objc_msgSend)(view, sel_registerName("hasMarkedText")) != 0;
}

static const char* substring(id view, unsigned long location, unsigned long length) {
  range proposed = {location, length};
  id result = ((id(*)(id, SEL, range, range*))objc_msgSend)(
      view, sel_registerName("attributedSubstringForProposedRange:actualRange:"), proposed, 0);
  if (result == 0) return "";
  return ((const char* (*)(id, SEL))objc_msgSend)(op(result, "string"), sel_registerName("UTF8String"));
}

static rect first_rect(id view) {
  range zero = {0, 0};
  rect result;
  SEL selector = sel_registerName("firstRectForCharacterRange:actualRange:");
#if defined(__x86_64__)
  ((void (*)(rect*, id, SEL, range, range*))objc_msgSend_stret)(&result, view, selector, zero, 0);
#else
  result = ((rect(*)(id, SEL, range, range*))objc_msgSend)(view, selector, zero, 0);
#endif
  return result;
}

/* The next TEXT_EDIT event, or NULL if there is none. */
static const crtgfx_text_edit* next_edit(crtgfx_window* window) {
  static crtgfx_event event;
  for (;;) {
    if (crtgfx_window_poll_event(window, &event) != CRTGFX_OK || event.type == CRTGFX_EVENT_NONE) return 0;
    if (event.type == CRTGFX_EVENT_TEXT_EDIT) return event.data.text_edit;
  }
}

static void expect_edit(
    crtgfx_window* window, const char* preedit, const char* commit, unsigned before, unsigned after,
    const char* what) {
  const crtgfx_text_edit* edit = next_edit(window);
  CHECK(edit != 0, what);
  if (edit == 0) return;
  CHECK(strcmp(edit->preedit_utf8, preedit) == 0, what);
  CHECK(strcmp(edit->commit_utf8, commit) == 0, what);
  CHECK(edit->delete_before == before && edit->delete_after == after, what);
}

static int set_editor(crtgfx_window* window, const char* text, unsigned cursor, unsigned anchor) {
  crtgfx_text_input_state state = {text, cursor, anchor, 10, 20, 2, 16};
  return crtgfx_window_set_text_input(window, &state);
}

int main(void) {
  crtgfx_window_desc desc = {"crtgfx text input test", 320, 200, 0};
  crtgfx_window* window = 0;
  id view;
  range end_of_marked = {1, 0};
  range none = {NOT_FOUND, 0};
  range r;
  const crtgfx_text_edit* edit;

  if (crtgfx_window_create(&desc, &window) != CRTGFX_OK) {
    fprintf(stderr, "crtgfx_macos_text_input: window create failed\n");
    return 1;
  }
  view = op(op(op(op(objc_getClass("NSApplication"), "sharedApplication"), "windows"), "firstObject"),
            "contentView");
  CHECK(view != 0 && op(view, "inputContext") != 0, "the content view is a text input client");
  while (next_edit(window) != 0) {
  }

  /* Inactive: the input method sees no document and nothing is reported. */
  CHECK(query_range(view, "selectedRange").location == NOT_FOUND, "no selection while inactive");
  insert(view, "x", none);
  CHECK(next_edit(window) == 0, "no edit while inactive");

  /* A Hangul composition after "a" + U+1F600 (5 bytes, 3 UTF-16 units). */
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80z", 5, 5) == CRTGFX_OK, "activate");
  CHECK(query_range(view, "selectedRange").location == 3, "caret in UTF-16 units");
  set_marked(view, "ㅎ", end_of_marked);
  edit = next_edit(window);
  CHECK(edit != 0 && strcmp(edit->preedit_utf8, "ㅎ") == 0 && edit->cursor_begin == 3 && edit->cursor_end == 3,
        "preedit and its caret in bytes");
  set_marked(view, "한", end_of_marked);
  expect_edit(window, "한", "", 0, 0, "preedit replaces preedit");
  CHECK(has_marked(view), "marked text");
  r = query_range(view, "markedRange");
  CHECK(r.location == 3 && r.length == 1, "marked range");
  CHECK(query_range(view, "selectedRange").location == 4, "caret after the marked text");
  CHECK(strcmp(substring(view, 3, 2), "한z") == 0, "the document includes the marked text");
  /* The application reports its committed text unchanged: keep composing. */
  CHECK(set_editor(window, "a\xf0\x9f\x98\x80z", 5, 5) == CRTGFX_OK && has_marked(view), "unchanged editor");

  /* Syllable boundary: commit, then start the next one in the same key press. */
  insert(view, "한", none);
  set_marked(view, "ㄱ", end_of_marked);
  expect_edit(window, "", "한", 0, 0, "commit");
  expect_edit(window, "ㄱ", "", 0, 0, "next preedit");
  CHECK(query_range(view, "markedRange").location == 4, "marked range follows the commit");
  op(view, "unmarkText");
  expect_edit(window, "", "ㄱ", 0, 0, "unmark commits");
  CHECK(!has_marked(view), "nothing marked");

  /* A selection is removed by the first edit that replaces it. */
  CHECK(set_editor(window, "hello", 4, 1) == CRTGFX_OK, "selection");
  r = query_range(view, "selectedRange");
  CHECK(r.location == 1 && r.length == 3, "selection range");
  insert(view, "EY", none);
  expect_edit(window, "", "EY", 3, 0, "commit replaces the selection");
  CHECK(strcmp(substring(view, 0, 4), "hEYo") == 0, "document after the commit");

  /* Replacement range around the caret (press-and-hold accents). */
  CHECK(set_editor(window, "cafe", 4, 4) == CRTGFX_OK, "accent target");
  r.location = 3;
  r.length = 1;
  insert(view, "é", r);
  expect_edit(window, "", "é", 1, 0, "replacement range");

  /* The Korean input method can also compose by rewriting inserted text. */
  CHECK(set_editor(window, "a", 1, 1) == CRTGFX_OK, "rewrite target");
  insert(view, "ㅎ", none);
  expect_edit(window, "", "ㅎ", 0, 0, "first jamo");
  CHECK(query_range(view, "selectedRange").location == 2, "caret after the jamo");
  r.location = 1;
  r.length = 1;
  insert(view, "하", r);
  expect_edit(window, "", "하", 3, 0, "syllable rewrites the jamo");

  /* A moved caret or a disabled editor cancels a composition. */
  CHECK(set_editor(window, "ab", 2, 2) == CRTGFX_OK, "editor");
  while (next_edit(window) != 0) {
  }
  set_marked(view, "하", end_of_marked);
  expect_edit(window, "하", "", 0, 0, "preedit");
  CHECK(set_editor(window, "ab", 1, 1) == CRTGFX_OK && !has_marked(view), "caret move");
  expect_edit(window, "", "", 0, 0, "caret move cancels");
  set_marked(view, "하", end_of_marked);
  expect_edit(window, "하", "", 0, 0, "preedit again");
  CHECK(first_rect(view).width == 2 && first_rect(view).height == 16, "candidate window rectangle");
  CHECK(crtgfx_window_set_text_input(window, 0) == CRTGFX_OK && !has_marked(view), "disable");
  expect_edit(window, "", "", 0, 0, "disable cancels");

  crtgfx_window_destroy(window);
  if (failures != 0) return 1;
  printf("crtgfx_macos_text_input: ok\n");
  return 0;
}
