#pragma once

#include "crtui/paint.h"
#include "crtui/widgets.h"

enum {
  CRTUI_MAX_PAGES = 32,
  CRTUI_MAX_COLLECTION_ROWS = 256,
  CRTUI_MAX_COLLECTION_COLUMNS = 16,
  CRTUI_MAX_DRAW_COMMANDS = 256,
  CRTUI_MAX_SPANS = 128,
  CRTUI_MAX_WIDGET_TEXT = 4096,
  CRTUI_MAX_IMAGE_FRAMES = 256,
  CRTUI_MAX_IMAGE_SEQUENCE_BYTES = 256 * 1024 * 1024,
  CRTUI_COLLECTION_CALENDAR = CRTUI_COLLECTION_MATRIX + 1,
  CRTUI_COLLECTION_KEYBOARD,
};

typedef struct crtui_page_entry {
  crtui_widget page;
  const char* title; /* owned by the page */
} crtui_page_entry;

typedef struct crtui_pages_data {
  crtui_pages_style style;
  size_t count;
  size_t active;
  crtui_page_entry entries[CRTUI_MAX_PAGES];
} crtui_pages_data;

static inline int crtui_collection_uses_cells(int32_t style) {
  return style == CRTUI_COLLECTION_MATRIX || style == CRTUI_COLLECTION_CALENDAR || style == CRTUI_COLLECTION_KEYBOARD;
}

typedef struct crtui_collection_data {
  crtui_widget key_target;
  int keyboard_shift;

  int32_t year, month;
  size_t first_day_cell;
  size_t rows, columns;
  size_t visible_count;
  uint16_t visible[CRTUI_MAX_COLLECTION_ROWS];
  uint8_t depth[CRTUI_MAX_COLLECTION_ROWS];
  uint8_t expanded[CRTUI_MAX_COLLECTION_ROWS];
  char* cells[];
} crtui_collection_data;

static inline int crtui_widget_has_image(crtui_widget_kind kind) {
  return kind == CRTUI_WIDGET_IMAGE || kind == CRTUI_WIDGET_IMAGE_BUTTON;
}

typedef struct crtui_canvas_data {
  size_t count;
  crtui_paint commands[];
} crtui_canvas_data;

typedef struct crtui_rich_text_data {
  size_t count;
  crtui_text_span spans[];
} crtui_rich_text_data;

typedef struct crtui_animation_track {
  int32_t from, to;
  uint32_t duration, elapsed;
  crtui_easing easing;
} crtui_animation_track;

typedef struct crtui_image_frame_data {
  uint8_t* pixels;
  uint32_t end_ms;
} crtui_image_frame_data;

typedef struct crtui_image_sequence {
  size_t count;
  size_t current;
  uint32_t elapsed;
  uint32_t repeats; /* UINT32_MAX means loop indefinitely */
  crtui_image_frame_data frames[];
} crtui_image_sequence;

void crtui_image_sequence_free(crtui_image_sequence* images);
crtui_result crtui_decode_gif(
    const void* bytes, size_t size, crtui_image_sequence** out_images, int32_t* out_width, int32_t* out_height);

/* Used by layout, rendering and hit testing. */
static inline int32_t crtui_pages_rail(crtui_pages_style style, int32_t width, int32_t height) {
  if (style == CRTUI_PAGES_TABS) return height < 30 ? height : 30;
  int32_t rail = width / 3;
  return rail < 112 ? rail : 112;
}
