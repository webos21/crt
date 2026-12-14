/*
 * macOS system input method adapter (TODO.md SDK-02.1b).
 *
 * Like window_cocoa.c this drives AppKit through the Objective-C runtime's C
 * ABI and includes no host SDK header.
 *
 * AppKit's input methods work against an NSTextInputClient's document. The
 * application owns the real text and reports it with
 * crtgfx_window_set_text_input(); this file keeps that surrounding text plus
 * the current marked (preedit) string, so the document the input method sees
 * is surrounding[0, selection) + marked + surrounding[selection end, ...).
 * The protocol counts UTF-16 units, the public crtgfx contract UTF-8 bytes.
 *
 * Key routing, only while an editor is active:
 *  - the input method composes or commits: CRTGFX_EVENT_TEXT_EDIT, and the
 *    key is consumed (no KEY_DOWN, as with a Wayland compositor's IME);
 *  - it hands back exactly the key's own characters with nothing composing:
 *    the ordinary KEY_DOWN + TEXT path, unchanged from an inactive editor;
 *  - it composes without marked text, rewriting what it inserted (the Korean
 *    input method does): commits with delete_before;
 *  - it turns the key into a command (Return, arrows, Tab, ...) or ignores
 *    it: KEY_DOWN, after whatever it committed first.
 */

#include "window_cocoa_ime.h"

typedef void* id;
typedef void* Class;
typedef void* SEL;
typedef void* IMP;
typedef signed char BOOL;
typedef unsigned long NSUInteger;

typedef struct {
  double x;
  double y;
} NSPoint;
typedef struct {
  double width;
  double height;
} NSSize;
typedef struct {
  NSPoint origin;
  NSSize size;
} NSRect;
typedef struct {
  NSUInteger location;
  NSUInteger length;
} NSRange;

extern id objc_msgSend(id self, SEL op, ...);
#if defined(__x86_64__)
extern void objc_msgSend_stret(void* out, id self, SEL op, ...);
#endif
extern Class objc_getClass(const char* name);
extern SEL sel_registerName(const char* name);
extern Class objc_allocateClassPair(Class superclass, const char* name, unsigned long extra_bytes);
extern void objc_registerClassPair(Class cls);
extern unsigned char class_addMethod(Class cls, SEL name, IMP imp, const char* types);
extern unsigned char class_addIvar(
    Class cls, const char* name, unsigned long size, unsigned char alignment, const char* types);
extern unsigned char class_addProtocol(Class cls, void* protocol);
extern void* objc_getProtocol(const char* name);
extern void* object_setInstanceVariable(id obj, const char* name, void* value);
extern void* object_getInstanceVariable(id obj, const char* name, void** out_value);

/* Real libSystem, declared here for the same reason as in window_cocoa.c. */
extern void* calloc(unsigned long count, unsigned long size);
extern void free(void* ptr);
extern void* memcpy(void* dst, const void* src, unsigned long size);
extern unsigned long strnlen(const char* text, unsigned long limit);

#define CRTGFX_IME_MAX_BYTES 4000u /* window.h's surrounding/preedit limit */
#define CRTGFX_NSNOTFOUND (~(NSUInteger)0 >> 1)
#define CRTGFX_NSUTF8STRINGENCODING 4u
#define CRTGFX_NSEVENT_MODIFIER_COMMAND (1u << 20)

struct crtgfx_cocoa_ime {
  crtgfx_weston_toplevel* toplevel;
  int active;
  /* The application's editor, in UTF-8 bytes. */
  char surrounding[CRTGFX_IME_MAX_BYTES + 1];
  unsigned long length, cursor, anchor;
  int x, y, width, height;
  /* Composition. */
  char marked[CRTGFX_IME_MAX_BYTES + 1];
  unsigned long marked_length;
  NSRange marked_selection; /* UTF-16 units inside `marked` */
  /* Working space, here and not on the stack: large locals would make this
   * dylib bind the stack protector to libSystem instead of the CRT libc. */
  char scratch[2 * CRTGFX_IME_MAX_BYTES + 1];
  /* The key press currently inside -interpretKeyEvents:. */
  id key_event;
  int composing_before, handled, command, echo;
};

static id send_op(id self, const char* selector) {
  return ((id(*)(id, SEL))objc_msgSend)(self, sel_registerName(selector));
}

static id send_id(id self, const char* selector, id arg) {
  return ((id(*)(id, SEL, id))objc_msgSend)(self, sel_registerName(selector), arg);
}

static BOOL send_responds(id self, const char* selector) {
  return ((BOOL(*)(id, SEL, SEL))objc_msgSend)(
      self, sel_registerName("respondsToSelector:"), sel_registerName(selector));
}

static NSRect send_rect(id self, const char* selector) {
#if defined(__x86_64__)
  NSRect result;
  ((void (*)(NSRect*, id, SEL))objc_msgSend_stret)(&result, self, sel_registerName(selector));
  return result;
#else
  return ((NSRect(*)(id, SEL))objc_msgSend)(self, sel_registerName(selector));
#endif
}

static NSRect send_convert_to_window(id view, NSRect rect) {
  SEL selector = sel_registerName("convertRect:toView:");
#if defined(__x86_64__)
  NSRect result;
  ((void (*)(NSRect*, id, SEL, NSRect, id))objc_msgSend_stret)(&result, view, selector, rect, 0);
  return result;
#else
  return ((NSRect(*)(id, SEL, NSRect, id))objc_msgSend)(view, selector, rect, 0);
#endif
}

static NSRect send_convert_to_screen(id window, NSRect rect) {
  SEL selector = sel_registerName("convertRectToScreen:");
#if defined(__x86_64__)
  NSRect result;
  ((void (*)(NSRect*, id, SEL, NSRect))objc_msgSend_stret)(&result, window, selector, rect);
  return result;
#else
  return ((NSRect(*)(id, SEL, NSRect))objc_msgSend)(window, selector, rect);
#endif
}

static struct crtgfx_cocoa_ime* ime_of(id view) {
  void* value = 0;
  if (view != 0) object_getInstanceVariable(view, "crtgfxIme", &value);
  return (struct crtgfx_cocoa_ime*)value;
}

/* The UTF-8 of an NSString or NSAttributedString, "" if none. */
static const char* string_utf8(id object) {
  const char* utf8;
  if (object == 0) return "";
  if (send_responds(object, "string")) object = send_op(object, "string");
  utf8 = ((const char* (*)(id, SEL))objc_msgSend)(object, sel_registerName("UTF8String"));
  return utf8 != 0 ? utf8 : "";
}

static NSUInteger utf16_units(const char* text, unsigned long bytes) {
  NSUInteger units = 0;
  unsigned long i;
  for (i = 0; i < bytes; ++i) {
    unsigned char c = (unsigned char)text[i];
    if ((c & 0xc0u) != 0x80u) units += c >= 0xf0u ? 2u : 1u;
  }
  return units;
}

/* The byte offset of UTF-16 offset `units`, clamped to the end. */
static unsigned long utf8_offset(const char* text, unsigned long bytes, NSUInteger units) {
  NSUInteger seen = 0;
  unsigned long i = 0;
  while (i < bytes && seen < units) {
    seen += (unsigned char)text[i] >= 0xf0u ? 2u : 1u;
    do ++i;
    while (i < bytes && ((unsigned char)text[i] & 0xc0u) == 0x80u);
  }
  return i;
}

static void selection_bytes(const struct crtgfx_cocoa_ime* ime, unsigned long* low, unsigned long* high) {
  *low = ime->cursor < ime->anchor ? ime->cursor : ime->anchor;
  *high = ime->cursor < ime->anchor ? ime->anchor : ime->cursor;
}

/* The echoed key goes out before anything the input method does after it. */
static void report_echo(struct crtgfx_cocoa_ime* ime) {
  if (!ime->echo) return;
  ime->echo = 0;
  crtgfx_cocoa_queue_key_down(ime->toplevel, ime->key_event);
}

static void note_edit(struct crtgfx_cocoa_ime* ime, const crtgfx_text_edit* edit) {
  crtgfx_event event = {0};
  report_echo(ime);
  event.type = CRTGFX_EVENT_TEXT_EDIT;
  event.data.text_edit = edit;
  crtgfx_weston_toplevel_note_event(ime->toplevel, &event);
}

/* Remove [start, end) from the surrounding text, insert `insert` there and
 * leave the caret after it -- what the application is about to do with the
 * edit, so later calls in the same key press see the right document. */
static void replace_surrounding(
    struct crtgfx_cocoa_ime* ime, unsigned long start, unsigned long end, const char* insert,
    unsigned long insert_length) {
  char* result = ime->scratch;
  unsigned long tail = ime->length - end;
  if (start + insert_length + tail > CRTGFX_IME_MAX_BYTES) insert_length = 0;
  memcpy(result, ime->surrounding, start);
  memcpy(result + start, insert, insert_length);
  memcpy(result + start + insert_length, ime->surrounding + end, tail);
  ime->length = start + insert_length + tail;
  result[ime->length] = '\0';
  memcpy(ime->surrounding, result, ime->length + 1);
  ime->cursor = ime->anchor = start + insert_length;
}

/* The bytes an edit removes around the caret: the selection, or -- with no
 * composition and no selection -- a replacement range that touches the caret
 * (press-and-hold accents, reconversion). */
static void deletion(
    const struct crtgfx_cocoa_ime* ime, NSRange replacement, uint32_t* before, uint32_t* after) {
  unsigned long low, high;
  selection_bytes(ime, &low, &high);
  if (low == high && ime->marked_length == 0 && replacement.location != CRTGFX_NSNOTFOUND) {
    unsigned long start = utf8_offset(ime->surrounding, ime->length, replacement.location);
    unsigned long end = utf8_offset(ime->surrounding, ime->length, replacement.location + replacement.length);
    if (start <= ime->cursor && end >= ime->cursor) {
      low = start;
      high = end;
    }
  }
  *before = (uint32_t)(ime->cursor - low);
  *after = (uint32_t)(high - ime->cursor);
}

static void commit_text(struct crtgfx_cocoa_ime* ime, const char* utf8, NSRange replacement) {
  crtgfx_text_edit edit = {0};
  unsigned long length = strnlen(utf8, CRTGFX_IME_MAX_BYTES + 1);
  if (length > CRTGFX_IME_MAX_BYTES) return;
  deletion(ime, replacement, &edit.delete_before, &edit.delete_after);
  edit.commit_utf8 = utf8;
  ime->marked_length = 0;
  note_edit(ime, &edit);
  replace_surrounding(ime, ime->cursor - edit.delete_before, ime->cursor + edit.delete_after, utf8, length);
}

static void discard_composition(id view, struct crtgfx_cocoa_ime* ime) {
  const crtgfx_text_edit cancel = {0};
  id context;
  if (ime->marked_length == 0) return;
  ime->marked_length = 0;
  context = send_op(view, "inputContext");
  if (context != 0) send_op(context, "discardMarkedText");
  note_edit(ime, &cancel);
}

/* ---- NSTextInputClient ---- */

static void view_insert_text(id self, SEL _cmd, id string, NSRange replacement) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  const char* utf8;
  (void)_cmd;
  if (ime == 0 || !ime->active) return;
  utf8 = string_utf8(string);
  ime->handled = 1;
  if (ime->key_event != 0 && !ime->composing_before && ime->marked_length == 0 &&
      replacement.location == CRTGFX_NSNOTFOUND) {
    const char* typed = string_utf8(send_op(ime->key_event, "characters"));
    unsigned long i = 0;
    while (utf8[i] != '\0' && utf8[i] == typed[i]) ++i;
    /* CRTGFX_EVENT_TEXT holds 7 bytes: one ordinary key's characters. */
    if (utf8[i] == '\0' && typed[i] == '\0' && i > 0 && i < 8) {
      /* The Korean input method composes by rewriting text it has already
       * inserted, so the document must show it before the next query. */
      unsigned long low, high;
      report_echo(ime);
      selection_bytes(ime, &low, &high);
      replace_surrounding(ime, low, high, utf8, i);
      ime->echo = 1;
      return;
    }
  }
  commit_text(ime, utf8, replacement);
}

static void view_set_marked_text(id self, SEL _cmd, id string, NSRange selected, NSRange replacement) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  crtgfx_text_edit edit = {0};
  const char* utf8;
  unsigned long length;
  (void)_cmd;
  if (ime == 0 || !ime->active) return;
  utf8 = string_utf8(string);
  length = strnlen(utf8, CRTGFX_IME_MAX_BYTES + 1);
  if (length > CRTGFX_IME_MAX_BYTES) return;
  ime->handled = 1;
  deletion(ime, replacement, &edit.delete_before, &edit.delete_after);
  if (edit.delete_before != 0 || edit.delete_after != 0) {
    replace_surrounding(ime, ime->cursor - edit.delete_before, ime->cursor + edit.delete_after, "", 0);
  }
  memcpy(ime->marked, utf8, length + 1);
  ime->marked_length = length;
  ime->marked_selection = selected;
  edit.preedit_utf8 = ime->marked;
  if (selected.location != CRTGFX_NSNOTFOUND) {
    edit.cursor_begin = (int32_t)utf8_offset(ime->marked, length, selected.location);
    edit.cursor_end = (int32_t)utf8_offset(ime->marked, length, selected.location + selected.length);
  } else {
    edit.cursor_begin = edit.cursor_end = -1;
  }
  note_edit(ime, &edit);
}

static void view_unmark_text(id self, SEL _cmd) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  NSRange none = {CRTGFX_NSNOTFOUND, 0};
  (void)_cmd;
  if (ime == 0 || ime->marked_length == 0) return;
  ime->handled = 1;
  commit_text(ime, ime->marked, none);
}

static BOOL view_has_marked_text(id self, SEL _cmd) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  (void)_cmd;
  return ime != 0 && ime->marked_length != 0;
}

static NSRange view_marked_range(id self, SEL _cmd) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  NSRange range = {CRTGFX_NSNOTFOUND, 0};
  unsigned long low, high;
  (void)_cmd;
  if (ime == 0 || ime->marked_length == 0) return range;
  selection_bytes(ime, &low, &high);
  range.location = utf16_units(ime->surrounding, low);
  range.length = utf16_units(ime->marked, ime->marked_length);
  return range;
}

static NSRange view_selected_range(id self, SEL _cmd) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  NSRange range = {CRTGFX_NSNOTFOUND, 0};
  unsigned long low, high;
  (void)_cmd;
  if (ime == 0 || !ime->active) return range;
  selection_bytes(ime, &low, &high);
  range.location = utf16_units(ime->surrounding, low);
  if (ime->marked_length == 0) {
    range.length = utf16_units(ime->surrounding, high) - range.location;
  } else if (ime->marked_selection.location != CRTGFX_NSNOTFOUND) {
    range.location += ime->marked_selection.location;
    range.length = ime->marked_selection.length;
  }
  return range;
}

static id view_attributed_substring(id self, SEL _cmd, NSRange proposed, NSRange* actual) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  char* document;
  unsigned long length, low, high, start, end;
  id string;
  id attributed;
  (void)_cmd;
  if (ime == 0 || !ime->active || proposed.location == CRTGFX_NSNOTFOUND) return 0;
  document = ime->scratch;
  if (ime->marked_length == 0) {
    length = ime->length;
    memcpy(document, ime->surrounding, length);
  } else {
    selection_bytes(ime, &low, &high);
    memcpy(document, ime->surrounding, low);
    memcpy(document + low, ime->marked, ime->marked_length);
    memcpy(document + low + ime->marked_length, ime->surrounding + high, ime->length - high);
    length = low + ime->marked_length + ime->length - high;
  }
  if (proposed.location > utf16_units(document, length)) return 0;
  start = utf8_offset(document, length, proposed.location);
  end = utf8_offset(document, length, proposed.location + proposed.length);
  if (actual != 0) {
    actual->location = utf16_units(document, start);
    actual->length = utf16_units(document + start, end - start);
  }
  string = send_op((id)objc_getClass("NSString"), "alloc");
  string = ((id(*)(id, SEL, const void*, NSUInteger, NSUInteger))objc_msgSend)(
      string, sel_registerName("initWithBytes:length:encoding:"), document + start, end - start,
      CRTGFX_NSUTF8STRINGENCODING);
  if (string == 0) return 0;
  attributed = send_op((id)objc_getClass("NSAttributedString"), "alloc");
  attributed = send_id(attributed, "initWithString:", string);
  send_op(string, "release");
  return send_op(attributed, "autorelease");
}

static id view_valid_attributes(id self, SEL _cmd) {
  (void)self;
  (void)_cmd;
  return send_op((id)objc_getClass("NSArray"), "array");
}

/* Where the input method puts its candidate window: the editor's caret
 * rectangle, window top-left points turned into screen coordinates. */
static NSRect view_first_rect(id self, SEL _cmd, NSRange range, NSRange* actual) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  NSRect rect = {{0, 0}, {0, 0}};
  id window;
  (void)_cmd;
  if (actual != 0) *actual = range;
  if (ime == 0) return rect;
  window = send_op(self, "window");
  if (window == 0) return rect;
  rect.origin.x = ime->x;
  rect.origin.y = send_rect(self, "bounds").size.height - ime->y - ime->height;
  rect.size.width = ime->width;
  rect.size.height = ime->height;
  return send_convert_to_screen(window, send_convert_to_window(self, rect));
}

static NSUInteger view_character_index(id self, SEL _cmd, NSPoint point) {
  (void)self;
  (void)_cmd;
  (void)point;
  return CRTGFX_NSNOTFOUND;
}

static void view_do_command(id self, SEL _cmd, SEL command) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  (void)_cmd;
  (void)command;
  if (ime != 0) ime->command = 1;
}

/* ---- NSResponder ---- */

static BOOL view_accepts_first_responder(id self, SEL _cmd) {
  (void)self;
  (void)_cmd;
  return 1;
}

static void view_key_down(id self, SEL _cmd, id event) {
  struct crtgfx_cocoa_ime* ime = ime_of(self);
  NSUInteger flags;
  id events;
  (void)_cmd;
  /* Otherwise the event pump already reported the key. Not calling up to
   * NSView also keeps AppKit from beeping at every key press. */
  if (ime == 0) return;
  flags = ((NSUInteger(*)(id, SEL))objc_msgSend)(event, sel_registerName("modifierFlags"));
  if (!crtgfx_cocoa_ime_owns_key(self, flags)) return;
  ime->key_event = event;
  ime->composing_before = ime->marked_length != 0;
  ime->handled = ime->command = ime->echo = 0;
  events = send_id((id)objc_getClass("NSArray"), "arrayWithObject:", event);
  send_id(self, "interpretKeyEvents:", events);
  if (ime->echo) {
    report_echo(ime);
  } else if (ime->command || (!ime->handled && !ime->composing_before && ime->marked_length == 0)) {
    crtgfx_cocoa_queue_key_down(ime->toplevel, event);
  }
  ime->key_event = 0;
}

static Class ensure_view_class(void) {
  static Class view_class;
  Class cls;
  void* protocol;

  if (view_class != 0) return view_class;
  cls = objc_allocateClassPair(objc_getClass("NSView"), "CrtgfxContentView", 0);
  if (cls == 0) return 0;
  class_addIvar(cls, "crtgfxIme", sizeof(void*), 3, "^v");
  /* -inputContext is nil unless the view's class adopts the protocol. */
  protocol = objc_getProtocol("NSTextInputClient");
  if (protocol != 0) class_addProtocol(cls, protocol);
#define ADD(selector, function, types) class_addMethod(cls, sel_registerName(selector), (IMP)function, types)
  ADD("acceptsFirstResponder", view_accepts_first_responder, "c@:");
  ADD("keyDown:", view_key_down, "v@:@");
  ADD("insertText:replacementRange:", view_insert_text, "v@:@{_NSRange=QQ}");
  ADD("setMarkedText:selectedRange:replacementRange:", view_set_marked_text, "v@:@{_NSRange=QQ}{_NSRange=QQ}");
  ADD("unmarkText", view_unmark_text, "v@:");
  ADD("hasMarkedText", view_has_marked_text, "c@:");
  ADD("markedRange", view_marked_range, "{_NSRange=QQ}@:");
  ADD("selectedRange", view_selected_range, "{_NSRange=QQ}@:");
  ADD("attributedSubstringForProposedRange:actualRange:", view_attributed_substring,
      "@@:{_NSRange=QQ}^{_NSRange=QQ}");
  ADD("validAttributesForMarkedText", view_valid_attributes, "@@:");
  ADD("firstRectForCharacterRange:actualRange:", view_first_rect,
      "{CGRect={CGPoint=dd}{CGSize=dd}}@:{_NSRange=QQ}^{_NSRange=QQ}");
  ADD("characterIndexForPoint:", view_character_index, "Q@:{CGPoint=dd}");
  ADD("doCommandBySelector:", view_do_command, "v@::");
#undef ADD
  objc_registerClassPair(cls);
  view_class = cls;
  return cls;
}

/* ---- window_cocoa.c interface ---- */

void* crtgfx_cocoa_ime_view_create(crtgfx_weston_toplevel* toplevel, double width, double height) {
  Class cls = ensure_view_class();
  struct crtgfx_cocoa_ime* ime;
  NSRect frame = {{0, 0}, {0, 0}};
  id view;

  if (cls == 0) return 0;
  ime = (struct crtgfx_cocoa_ime*)calloc(1, sizeof(*ime));
  if (ime == 0) return 0;
  ime->toplevel = toplevel;
  frame.size.width = width;
  frame.size.height = height;
  view = send_op((id)cls, "alloc");
  view = ((id(*)(id, SEL, NSRect))objc_msgSend)(view, sel_registerName("initWithFrame:"), frame);
  if (view == 0) {
    free(ime);
    return 0;
  }
  object_setInstanceVariable(view, "crtgfxIme", ime);
  return view;
}

void crtgfx_cocoa_ime_view_detach(void* view) {
  struct crtgfx_cocoa_ime* ime = ime_of(view);
  if (ime == 0) return;
  object_setInstanceVariable(view, "crtgfxIme", 0);
  free(ime);
}

int crtgfx_cocoa_ime_set_text_input(void* view, const crtgfx_text_input_state* state) {
  struct crtgfx_cocoa_ime* ime = ime_of(view);
  unsigned long length, i;
  int moved;
  id context;

  if (ime == 0) return CRTGFX_ERROR_UNSUPPORTED;
  if (state == 0) {
    if (ime->active) discard_composition(view, ime);
    ime->active = 0;
    return CRTGFX_OK;
  }
  length = strnlen(state->surrounding_utf8, CRTGFX_IME_MAX_BYTES + 1);
  if (length > CRTGFX_IME_MAX_BYTES) return CRTGFX_ERROR_INVALID_ARGUMENT;
  moved = !ime->active || length != ime->length || state->cursor != ime->cursor || state->anchor != ime->anchor;
  for (i = 0; !moved && i < length; ++i) moved = state->surrounding_utf8[i] != ime->surrounding[i];
  /* The editor changed under a composition (a click, a program edit). */
  if (moved && ime->active) discard_composition(view, ime);
  memcpy(ime->surrounding, state->surrounding_utf8, length + 1);
  ime->length = length;
  ime->cursor = state->cursor;
  ime->anchor = state->anchor;
  if (ime->x != state->x || ime->y != state->y || ime->width != state->width || ime->height != state->height) {
    ime->x = state->x;
    ime->y = state->y;
    ime->width = state->width;
    ime->height = state->height;
    context = send_op(view, "inputContext");
    if (context != 0) send_op(context, "invalidateCharacterCoordinates");
  }
  ime->active = 1;
  return CRTGFX_OK;
}

void crtgfx_cocoa_ime_focus_lost(void* view) {
  struct crtgfx_cocoa_ime* ime = ime_of(view);
  if (ime != 0) discard_composition(view, ime);
}

int crtgfx_cocoa_ime_owns_key(void* view, unsigned long modifier_flags) {
  struct crtgfx_cocoa_ime* ime = ime_of(view);
  return ime != 0 && ime->active && (modifier_flags & CRTGFX_NSEVENT_MODIFIER_COMMAND) == 0;
}
