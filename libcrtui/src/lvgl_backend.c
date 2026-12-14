/* crtui's private LVGL software renderer: the "CRT display adapter" of
 * docs/acceptance/crtui_acceptance.md Tranche 1. LVGL draws into a CPU buffer (software
 * draw unit only, no GPU backend); the result is copied out as BGRA8888 for
 * the caller to hand to crtgfx. Every widget is styled explicitly here, so the
 * look is defined by CRT code and does not depend on an LVGL theme. */

#include "render_tree.h"
#include "widget_content.h"

#include <lvgl/lvgl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* The fixed default look (0xRRGGBB). crtui_acceptance.md lists the same values
 * so the pixel test and any later theme work have one source of truth. */
#define CRTUI_COLOR_WINDOW_BG 0xF0F0F0
#define CRTUI_COLOR_TEXT 0x202020
#define CRTUI_COLOR_BUTTON_BG 0x2D6CDF
#define CRTUI_COLOR_BUTTON_TEXT 0xFFFFFF
#define CRTUI_COLOR_DISABLED_BG 0xB0B0B0
#define CRTUI_COLOR_TRACK 0xC8C8C8
#define CRTUI_COLOR_SLIDER_FILL 0x2D6CDF
#define CRTUI_COLOR_SLIDER_KNOB 0x1E4FA8
#define CRTUI_COLOR_PROGRESS_FILL 0x2ECC71
#define CRTUI_COLOR_BUTTON_PRESSED 0x1E4FA8
#define CRTUI_COLOR_FOCUS_RING 0xFF9800
#define CRTUI_COLOR_SWITCH_KNOB 0xFFFFFF
#define CRTUI_COLOR_INPUT_BG 0xFFFFFF
#define CRTUI_COLOR_INPUT_BORDER 0xA0A0A0
#define CRTUI_COLOR_INPUT_PLACEHOLDER 0x909090
#define CRTUI_COLOR_CHECK_BORDER 0x2D6CDF

extern const uint8_t crtui_cjk_font_data[];
extern const uint32_t crtui_cjk_font_size;

enum { CRTUI_RENDER_FONT_COUNT = 3 };

struct crtui_lvgl_backend {
  lv_display_t* display;
  uint8_t* buffer_raw;
  uint8_t* buffer; /* 64-byte aligned view of buffer_raw */
  size_t buffer_size;
  int32_t width, height;
  uint64_t version;
  int has_version;
  uint32_t z_begin, z_end;
  int transparent;
  lv_font_t primary_fonts[CRTUI_RENDER_FONT_COUNT];
  lv_font_t* cjk_fonts[CRTUI_RENDER_FONT_COUNT];
  /* Image widgets: descriptors and pixel copies LVGL points into. They live
   * from one rebuild to the next (LVGL may keep referring to a source between
   * frames) and are released only after the objects using them are gone. */
  lv_image_dsc_t* images;
  uint8_t** image_data;
  size_t image_count;
};

/* LVGL keeps process-wide state: initialize on the first backend, deinitialize
 * when the last one is destroyed. */
static int lvgl_users = 0;

static uint32_t crtui_tick_ms(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (uint32_t)((uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u);
}

static void crtui_flush(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
  (void)area;
  (void)pixels; /* the persistent buffer is copied out by crtui_lvgl_render() */
  lv_display_flush_ready(display);
}

static void style_plain(lv_obj_t* obj, lv_part_t part) {
  lv_obj_set_style_border_width(obj, 0, part);
  lv_obj_set_style_outline_width(obj, 0, part);
  lv_obj_set_style_shadow_width(obj, 0, part);
  lv_obj_set_style_pad_all(obj, 0, part);
  lv_obj_set_style_radius(obj, 0, part);
}

static void style_fill(lv_obj_t* obj, uint32_t rgb, lv_part_t part) {
  lv_obj_set_style_bg_color(obj, lv_color_hex(rgb), part);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, part);
}

static crtui_result init_fonts(crtui_lvgl_backend* backend) {
  static const lv_font_t* const primary[] = {
    &lv_font_montserrat_14, &lv_font_montserrat_12, &lv_font_montserrat_20,
  };
  static const int32_t sizes[] = {14, 12, 20};
  for (size_t i = 0; i < CRTUI_RENDER_FONT_COUNT; ++i) {
    lv_font_t* cjk = lv_tiny_ttf_create_data(crtui_cjk_font_data, crtui_cjk_font_size, sizes[i]);
    if (cjk == NULL) return CRTUI_ERROR_IO;
    backend->cjk_fonts[i] = cjk;
    backend->primary_fonts[i] = *primary[i];
    backend->primary_fonts[i].fallback = cjk;
  }
  return CRTUI_OK;
}

static const lv_font_t* font_for(const lv_obj_t* obj, crtui_font font) {
  const crtui_lvgl_backend* backend = lv_display_get_user_data(lv_obj_get_display(obj));
  size_t index = font == CRTUI_FONT_SMALL ? 1 : font == CRTUI_FONT_LARGE ? 2 : 0;
  return &backend->primary_fonts[index];
}

/* Byte offset -> character index (the LVGL textarea cursor counts characters). */
static uint32_t char_index_for(const char* text, int32_t byte_offset) {
  uint32_t chars = 0;
  for (int32_t i = 0; text != NULL && i < byte_offset && text[i] != '\0'; ++i) {
    if (((unsigned char)text[i] & 0xC0u) != 0x80u) ++chars;
  }
  return chars;
}

static void release_images(crtui_lvgl_backend* backend) {
  for (size_t i = 0; i < backend->image_count; ++i) {
    free(backend->image_data[i]);
  }
  free(backend->image_data);
  free(backend->images);
  backend->image_data = NULL;
  backend->images = NULL;
  backend->image_count = 0;
}

/* Applies the widget's style overrides on top of the CRT default look. The
 * mapping (background = main fill, foreground = accent) is documented in
 * crtui/ui.h. */
static void apply_style(lv_obj_t* obj, const crtui_render_item* item) {
  const crtui_style* st = &item->style;
  uint32_t m = st->mask;
  if (m == 0) return;
  crtui_widget_kind kind = item->kind;
  if ((m & CRTUI_STYLE_BACKGROUND) != 0) {
    style_fill(obj, st->background_rgb, LV_PART_MAIN);
  }
  if ((m & CRTUI_STYLE_FOREGROUND) != 0) {
    lv_color_t fg = lv_color_hex(st->foreground_rgb);
    switch (kind) {
      case CRTUI_WIDGET_BUTTON: {
        lv_obj_t* label = lv_obj_get_child(obj, 0);
        if (label != NULL) lv_obj_set_style_text_color(label, fg, LV_PART_MAIN);
        break;
      }
      case CRTUI_WIDGET_SLIDER:
        style_fill(obj, st->foreground_rgb, LV_PART_INDICATOR);
        style_fill(obj, st->foreground_rgb, LV_PART_KNOB);
        break;
      case CRTUI_WIDGET_PROGRESS:
        style_fill(obj, st->foreground_rgb, LV_PART_INDICATOR);
        break;
      case CRTUI_WIDGET_SWITCH:
        style_fill(obj, st->foreground_rgb, (lv_part_t)((int)LV_PART_INDICATOR | (int)LV_STATE_CHECKED));
        break;
      case CRTUI_WIDGET_CHECKBOX:
        lv_obj_set_style_text_color(obj, fg, LV_PART_MAIN);
        style_fill(obj, st->foreground_rgb, (lv_part_t)((int)LV_PART_INDICATOR | (int)LV_STATE_CHECKED));
        break;
      default:
        lv_obj_set_style_text_color(obj, fg, LV_PART_MAIN);
        break;
    }
  }
  if ((m & CRTUI_STYLE_BORDER_COLOR) != 0) {
    lv_obj_set_style_border_color(obj, lv_color_hex(st->border_rgb), LV_PART_MAIN);
  }
  if ((m & CRTUI_STYLE_BORDER_WIDTH) != 0) {
    lv_obj_set_style_border_width(obj, st->border_width, LV_PART_MAIN);
    if (st->border_width > 0 && (m & CRTUI_STYLE_BORDER_COLOR) == 0) {
      lv_obj_set_style_border_color(obj, lv_color_hex(0x000000), LV_PART_MAIN);
    }
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
  }
  if ((m & CRTUI_STYLE_RADIUS) != 0) {
    lv_obj_set_style_radius(obj, st->radius, LV_PART_MAIN);
    if (kind == CRTUI_WIDGET_SLIDER || kind == CRTUI_WIDGET_PROGRESS) {
      lv_obj_set_style_radius(obj, st->radius, LV_PART_INDICATOR);
    }
  }
  if ((m & CRTUI_STYLE_OPACITY) != 0) {
    lv_obj_set_style_opa(obj, st->opacity, LV_PART_MAIN);
  }
  if ((m & CRTUI_STYLE_FONT) != 0) {
    lv_obj_set_style_text_font(obj, font_for(obj, st->font), LV_PART_MAIN);
    if (kind == CRTUI_WIDGET_BUTTON) {
      lv_obj_t* label = lv_obj_get_child(obj, 0);
      if (label != NULL) lv_obj_set_style_text_font(label, font_for(obj, st->font), LV_PART_MAIN);
    }
  }
  if ((m & CRTUI_STYLE_TEXT_ALIGN) != 0) {
    lv_text_align_t align = st->text_align == CRTUI_TEXT_ALIGN_CENTER ? LV_TEXT_ALIGN_CENTER
                            : st->text_align == CRTUI_TEXT_ALIGN_END  ? LV_TEXT_ALIGN_RIGHT
                                                                       : LV_TEXT_ALIGN_LEFT;
    lv_obj_set_style_text_align(obj, align, LV_PART_MAIN);
  }
}

static lv_obj_t* create_placeholder(const crtui_render_item* item, lv_obj_t* parent) {
  lv_obj_t* obj = lv_obj_create(parent);
  if (obj == NULL) return NULL;
  style_plain(obj, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_scrollable(obj, false);
  lv_obj_set_pos(obj, item->x, item->y);
  lv_obj_set_size(obj, item->width, item->height);
  if (!item->visible) lv_obj_set_hidden(obj, true);
  return obj;
}

static lv_obj_t* widget_box(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgb) {
  lv_obj_t* box = lv_obj_create(parent);
  style_plain(box, LV_PART_MAIN);
  style_fill(box, rgb, LV_PART_MAIN);
  lv_obj_set_scrollable(box, false);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  return box;
}

static void widget_label(lv_obj_t* parent, const char* text, int32_t indent, uint32_t rgb) {
  lv_obj_t* label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_width(label, LV_PCT(100));
  lv_obj_set_style_pad_left(label, indent, LV_PART_MAIN);
  lv_obj_set_style_text_color(label, lv_color_hex(rgb), LV_PART_MAIN);
  lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
}

static lv_obj_t* render_pages(lv_obj_t* parent, const crtui_render_item* item) {
  lv_obj_t* obj = lv_obj_create(parent);
  style_plain(obj, LV_PART_MAIN);
  style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
  const crtui_pages_data* pages = item->content;
  int tabs = pages->style == CRTUI_PAGES_TABS;
  int32_t extent = tabs ? item->width : item->height;
  int32_t rail = crtui_pages_rail(pages->style, item->width, item->height);
  for (size_t i = 0; i < pages->count && extent > 0 && rail > 0; ++i) {
    int32_t start = (int32_t)((int64_t)i * extent / pages->count);
    int32_t end = (int32_t)((int64_t)(i + 1) * extent / pages->count);
    if (end == start) continue;
    int active = i == pages->active;
    lv_obj_t* cell = widget_box(obj, tabs ? start : 0, tabs ? 0 : start,
                               tabs ? end - start : rail, tabs ? rail : end - start,
                               active ? CRTUI_COLOR_BUTTON_BG : CRTUI_COLOR_TRACK);
    widget_label(cell, pages->entries[i].title, 4, active ? CRTUI_COLOR_BUTTON_TEXT : CRTUI_COLOR_TEXT);
  }
  return obj;
}

static lv_obj_t* render_collection(lv_obj_t* parent, const crtui_render_item* item) {
  lv_obj_t* obj = lv_obj_create(parent);
  style_plain(obj, LV_PART_MAIN);
  style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
  const crtui_collection_data* data = item->content;
  if (data == NULL || item->width <= 0 || item->height <= 0) return obj;
  if (item->variant == CRTUI_COLLECTION_PICKER) {
    if (item->value >= 0) {
      int32_t margin = item->width < 72 ? 0 : 18;
      lv_obj_t* center = widget_box(obj, margin, 0, item->width - 2 * margin, item->height, CRTUI_COLOR_INPUT_BG);
      widget_label(center, data->cells[item->value], 4, CRTUI_COLOR_TEXT);
      if (margin != 0) {
        widget_label(widget_box(obj, 0, 0, margin, item->height, CRTUI_COLOR_TRACK), "<", 4, CRTUI_COLOR_TEXT);
        widget_label(widget_box(obj, item->width - margin, 0, margin, item->height, CRTUI_COLOR_TRACK),
                     ">", 4, CRTUI_COLOR_TEXT);
      }
    }
    return obj;
  }
  for (size_t i = 0; i < data->visible_count; ++i) {
    int32_t top = (int32_t)((int64_t)i * item->height / data->visible_count);
    int32_t bottom = (int32_t)((int64_t)(i + 1) * item->height / data->visible_count);
    if (bottom == top) continue;
    size_t row = data->visible[i];
    for (size_t col = 0; col < data->columns; ++col) {
      size_t index = row * data->columns + col;
      int cells = crtui_collection_uses_cells(item->variant);
      int selected = (cells ? index : row) == (size_t)item->value;
      uint32_t fg = selected ? CRTUI_COLOR_BUTTON_TEXT : CRTUI_COLOR_TEXT;
      uint32_t bg = (cells ? (row + col) % 2 : i % 2) == 0 ? CRTUI_COLOR_INPUT_BG : CRTUI_COLOR_WINDOW_BG;
      if (selected) bg = CRTUI_COLOR_BUTTON_BG;
      int32_t left = (int32_t)((int64_t)col * item->width / data->columns);
      int32_t right = (int32_t)((int64_t)(col + 1) * item->width / data->columns);
      if (left == right) continue;
      lv_obj_t* cell = widget_box(obj, left, top, right - left, bottom - top, bg);
      int32_t indent = 4;
      if (item->variant == CRTUI_COLLECTION_TREE) {
        indent += 16 * data->depth[row];
        if (row + 1 < data->rows && data->depth[row + 1] > data->depth[row]) {
          widget_label(cell, data->expanded[row] ? "-" : "+", indent, fg);
        }
        indent += 16;
      }
      const char* label = data->cells[index];
      char capital[2] = {0};
      if (item->variant == CRTUI_COLLECTION_KEYBOARD && data->keyboard_shift &&
          label[0] >= 'a' && label[0] <= 'z' && label[1] == '\0') {
        capital[0] = (char)(label[0] - 'a' + 'A');
        label = capital;
      }
      widget_label(cell, label, indent, fg);
    }
  }
  return obj;
}

static lv_obj_t* render_value(lv_obj_t* parent, const crtui_render_item* item) {
  if (item->variant == CRTUI_VALUE_METER) {
    lv_obj_t* obj = lv_arc_create(parent);
    style_plain(obj, LV_PART_MAIN);
    lv_obj_set_style_arc_color(obj, lv_color_hex(CRTUI_COLOR_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_color(obj, lv_color_hex(CRTUI_COLOR_BUTTON_BG), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(obj, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_width(obj, 6, LV_PART_INDICATOR);
    lv_obj_set_style_opa(obj, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_arc_set_range(obj, item->min_value, item->max_value);
    lv_arc_set_value(obj, item->value);
    return obj;
  }

  lv_obj_t* obj = lv_obj_create(parent);
  style_plain(obj, LV_PART_MAIN);
  if (item->variant == CRTUI_VALUE_INDICATOR) {
    style_fill(obj, 0x25B36A, LV_PART_MAIN);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, (lv_opa_t)(32 + 223 * (item->value - item->min_value) /
                                         (item->max_value - item->min_value)), LV_PART_MAIN);
  } else {
    char number[24];
    snprintf(number, sizeof(number), "-   %d   +", (int)item->value);
    style_fill(obj, CRTUI_COLOR_TRACK, LV_PART_MAIN);
    widget_label(obj, number, 4, CRTUI_COLOR_TEXT);
  }
  return obj;
}

static lv_area_t paint_area(lv_area_t bounds, crtui_rect rect) {
  int32_t x = bounds.x1 + rect.x;
  int32_t y = bounds.y1 + rect.y;
  return (lv_area_t){x, y, x + rect.width - 1, y + rect.height - 1};
}

static int32_t cubic_coordinate(int32_t start, int32_t control1, int32_t control2, int32_t end, int step) {
  const int total = 24;
  int remaining = total - step;
  return (start * remaining * remaining * remaining + 3 * control1 * remaining * remaining * step +
          3 * control2 * remaining * step * step + end * step * step * step) / (total * total * total);
}

static void draw_canvas(lv_event_t* event) {
  const crtui_canvas_data* data = lv_event_get_user_data(event);
  lv_obj_t* obj = lv_event_get_target(event);
  lv_layer_t* layer = lv_event_get_layer(event);
  lv_area_t bounds;
  lv_obj_get_coords(obj, &bounds);
  lv_area_t previous = layer->_clip_area;
  lv_area_t clip = {
    bounds.x1 > previous.x1 ? bounds.x1 : previous.x1,
    bounds.y1 > previous.y1 ? bounds.y1 : previous.y1,
    bounds.x2 < previous.x2 ? bounds.x2 : previous.x2,
    bounds.y2 < previous.y2 ? bounds.y2 : previous.y2,
  };
  if (clip.x1 > clip.x2 || clip.y1 > clip.y2) return;
  layer->_clip_area = clip;
  for (size_t i = 0; i < data->count; ++i) {
    const crtui_paint* op = &data->commands[i];
    lv_color_t color = lv_color_hex(op->rgb);
    switch (op->kind) {
      case CRTUI_PAINT_RECT:
      case CRTUI_PAINT_LINEAR_GRADIENT: {
        lv_draw_rect_dsc_t dsc;
        lv_draw_rect_dsc_init(&dsc);
        dsc.bg_color = color;
        dsc.bg_opa = op->opacity;
        dsc.radius = op->as.rect.radius;
        if (op->kind == CRTUI_PAINT_LINEAR_GRADIENT) {
          dsc.bg_grad.dir = LV_GRAD_DIR_VER;
          dsc.bg_grad.stops_count = 2;
          dsc.bg_grad.stops[0] = (lv_grad_stop_t){color, LV_OPA_COVER, 0};
          dsc.bg_grad.stops[1] = (lv_grad_stop_t){lv_color_hex(op->as.rect.end_rgb), LV_OPA_COVER, 255};
        }
        lv_area_t area = paint_area(bounds, op->as.rect.bounds);
        lv_draw_rect(layer, &dsc, &area);
        break;
      }
      case CRTUI_PAINT_LINE: {
        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = color;
        dsc.opa = op->opacity;
        dsc.width = op->as.line.width;
        dsc.p1 = (lv_point_precise_t){bounds.x1 + op->as.line.start.x, bounds.y1 + op->as.line.start.y};
        dsc.p2 = (lv_point_precise_t){bounds.x1 + op->as.line.end.x, bounds.y1 + op->as.line.end.y};
        lv_draw_line(layer, &dsc);
        break;
      }
      case CRTUI_PAINT_CUBIC: {
        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = color;
        dsc.opa = op->opacity;
        dsc.width = op->as.cubic.width;
        dsc.round_start = dsc.round_end = 1;
        dsc.p1 = (lv_point_precise_t){bounds.x1 + op->as.cubic.start.x, bounds.y1 + op->as.cubic.start.y};
        for (int step = 1; step <= 24; ++step) {
          dsc.p2.x = bounds.x1 + cubic_coordinate(
              op->as.cubic.start.x, op->as.cubic.control1.x, op->as.cubic.control2.x, op->as.cubic.end.x, step);
          dsc.p2.y = bounds.y1 + cubic_coordinate(
              op->as.cubic.start.y, op->as.cubic.control1.y, op->as.cubic.control2.y, op->as.cubic.end.y, step);
          lv_draw_line(layer, &dsc);
          dsc.p1 = dsc.p2;
        }
        break;
      }
      case CRTUI_PAINT_TRIANGLE: {
        lv_draw_triangle_dsc_t dsc;
        lv_draw_triangle_dsc_init(&dsc);
        dsc.color = color;
        dsc.opa = op->opacity;
        for (size_t point = 0; point < 3; ++point) {
          dsc.p[point] = (lv_point_precise_t){
            bounds.x1 + op->as.triangle.points[point].x, bounds.y1 + op->as.triangle.points[point].y};
        }
        lv_draw_triangle(layer, &dsc);
        break;
      }
      case CRTUI_PAINT_ARC: {
        lv_draw_arc_dsc_t dsc;
        lv_draw_arc_dsc_init(&dsc);
        dsc.center = (lv_point_t){bounds.x1 + op->as.arc.center.x, bounds.y1 + op->as.arc.center.y};
        dsc.color = color;
        dsc.opa = op->opacity;
        dsc.radius = (uint16_t)op->as.arc.radius;
        dsc.width = op->as.arc.width;
        dsc.start_angle = op->as.arc.start_degrees;
        dsc.end_angle = op->as.arc.end_degrees;
        lv_draw_arc(layer, &dsc);
        break;
      }
      case CRTUI_PAINT_TEXT: {
        lv_draw_label_dsc_t dsc;
        lv_draw_label_dsc_init(&dsc);
        dsc.text = op->as.text.utf8;
        dsc.font = font_for(obj, op->as.text.font);
        dsc.color = color;
        dsc.opa = op->opacity;
        lv_area_t area = paint_area(bounds, op->as.text.bounds);
        lv_draw_label(layer, &dsc, &area);
        break;
      }
    }
  }
  layer->_clip_area = previous;
}

static lv_obj_t* render_rich_text(lv_obj_t* parent, const crtui_render_item* item) {
  lv_obj_t* obj = lv_spangroup_create(parent);
  const crtui_rich_text_data* data = item->content;
  if (data != NULL) {
    for (size_t i = 0; i < data->count; ++i) {
      const crtui_text_span* source = &data->spans[i];
      lv_span_t* span = lv_spangroup_add_span(obj);
      if (span == NULL) break;
      lv_style_t* style = lv_span_get_style(span);
      lv_style_set_text_font(style, font_for(obj, source->font));
      lv_style_set_text_color(style, lv_color_hex(source->rgb));
      int decor = 0;
      if (source->decorations & CRTUI_TEXT_UNDERLINE) decor |= LV_TEXT_DECOR_UNDERLINE;
      if (source->decorations & CRTUI_TEXT_STRIKE) decor |= LV_TEXT_DECOR_STRIKETHROUGH;
      lv_style_set_text_decor(style, (lv_text_decor_t)decor);
      lv_spangroup_set_span_text(obj, span, source->utf8);
    }
  }
  return obj;
}

/* A one-pixel axis has no extent in the renderer's transform calculation.
 * Sample that degenerate axis in CRT coordinates and pass a native-size image. */
static uint8_t* sample_thin_image(const crtui_render_item* item) {
  int32_t w = item->width, h = item->height;
  int32_t sw = item->image_width, sh = item->image_height;
  int64_t scaled_w = w, scaled_h = h;
  if (item->variant == CRTUI_IMAGE_CONTAIN || item->variant == CRTUI_IMAGE_COVER) {
    int fit_width = (int64_t)w * sh <= (int64_t)h * sw;
    if (item->variant == CRTUI_IMAGE_COVER) fit_width = !fit_width;
    if (fit_width) scaled_h = ((int64_t)w * sh + sw - 1) / sw;
    else scaled_w = ((int64_t)h * sw + sh - 1) / sh;
  }
  int64_t ox = (w - scaled_w) / 2, oy = (h - scaled_h) / 2;
  uint8_t* pixels = calloc((size_t)w * h, 4);
  if (pixels == NULL) return NULL;
  for (int32_t y = 0; y < h; ++y) {
    int64_t sy = y - oy;
    if (sy < 0 || sy >= scaled_h) continue;
    for (int32_t x = 0; x < w; ++x) {
      int64_t sx = x - ox;
      if (sx < 0 || sx >= scaled_w) continue;
      size_t src = (size_t)(sy * sh / scaled_h) * sw + (size_t)(sx * sw / scaled_w);
      memcpy(pixels + ((size_t)y * w + x) * 4, item->image_pixels + src * 4, 4);
    }
  }
  return pixels;
}

static lv_obj_t* render_image(crtui_lvgl_backend* backend, const crtui_render_item* item, lv_obj_t* parent) {
  if (item->image_pixels == NULL || item->width <= 0 || item->height <= 0) return NULL;
  int thin = item->variant != CRTUI_IMAGE_TILE && (item->image_width == 1 || item->image_height == 1);
  if (thin && (item->width > CRTUI_IMAGE_MAX_SIDE || item->height > CRTUI_IMAGE_MAX_SIDE)) return NULL;
  int32_t width = thin ? item->width : item->image_width;
  int32_t height = thin ? item->height : item->image_height;
  size_t bytes = (size_t)width * height * 4;
  uint8_t* pixels = thin ? sample_thin_image(item) : malloc(bytes);
  if (pixels == NULL) return NULL;
  if (!thin) memcpy(pixels, item->image_pixels, bytes);

  /* Descriptor and pixels live at stable addresses until the scene is replaced. */
  lv_image_dsc_t* dsc = &backend->images[backend->image_count];
  dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
  dsc->header.cf = LV_COLOR_FORMAT_ARGB8888;
  dsc->header.w = (uint32_t)width;
  dsc->header.h = (uint32_t)height;
  dsc->header.stride = (uint32_t)width * 4u;
  dsc->data_size = (uint32_t)bytes;
  dsc->data = pixels;
  backend->image_data[backend->image_count++] = pixels;

  lv_obj_t* obj = lv_image_create(parent);
  if (obj == NULL) return NULL;
  lv_image_set_src(obj, dsc);
  if (thin) {
    lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_TOP_LEFT);
  } else {
    switch (item->variant) {
      case CRTUI_IMAGE_CONTAIN: lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_CONTAIN); break;
      case CRTUI_IMAGE_COVER: lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_COVER); break;
      case CRTUI_IMAGE_TILE: lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_TILE); break;
      default: lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_STRETCH); break;
    }
  }
  style_plain(obj, LV_PART_MAIN);
  return obj;
}

static lv_obj_t* create_object(crtui_lvgl_backend* backend, const crtui_render_item* item, lv_obj_t* parent) {
  lv_obj_t* obj = NULL;
  switch (item->kind) {
    case CRTUI_WIDGET_PAGES:
      obj = render_pages(parent, item);
      break;
    case CRTUI_WIDGET_COLLECTION:
      obj = render_collection(parent, item);
      break;
    case CRTUI_WIDGET_VALUE:
      obj = render_value(parent, item);
      break;
    case CRTUI_WIDGET_CANVAS:
      obj = lv_obj_create(parent);
      style_plain(obj, LV_PART_MAIN);
      lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
      /* The render snapshot borrows model data. The display is refreshed
       * synchronously and rebuilt after a model mutation. */
      if (item->content != NULL) lv_obj_add_event_cb(obj, draw_canvas, LV_EVENT_DRAW_MAIN, (void*)item->content);
      break;
    case CRTUI_WIDGET_RICH_TEXT:
      obj = render_rich_text(parent, item);
      break;
    case CRTUI_WIDGET_PAGE:
    case CRTUI_WIDGET_GRID:
    case CRTUI_WIDGET_CONTAINER:
    case CRTUI_WIDGET_ROW:
    case CRTUI_WIDGET_COLUMN:
    case CRTUI_WIDGET_STACK:
    case CRTUI_WIDGET_SCROLL_VIEW:
    case CRTUI_WIDGET_LIST:
      obj = lv_obj_create(parent);
      style_plain(obj, LV_PART_MAIN);
      lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
      break;
    case CRTUI_WIDGET_TEXT:
      obj = lv_label_create(parent);
      lv_label_set_text(obj, item->text != NULL ? item->text : "");
      lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_CLIP);
      lv_obj_set_style_text_color(obj, lv_color_hex(CRTUI_COLOR_TEXT), LV_PART_MAIN);
      break;
    case CRTUI_WIDGET_IMAGE_BUTTON:
    case CRTUI_WIDGET_BUTTON: {
      obj = lv_button_create(parent);
      style_plain(obj, LV_PART_MAIN);
      lv_obj_set_style_radius(obj, 6, LV_PART_MAIN);
      style_fill(obj,
                 !item->enabled ? CRTUI_COLOR_DISABLED_BG
                                : (item->pressed ? CRTUI_COLOR_BUTTON_PRESSED : CRTUI_COLOR_BUTTON_BG),
                 LV_PART_MAIN);
      if (item->kind == CRTUI_WIDGET_IMAGE_BUTTON) {
        crtui_render_item image = *item;
        image.width -= 8;
        image.height -= 8;
        lv_obj_t* icon = render_image(backend, &image, obj);
        if (icon != NULL) {
          lv_obj_set_size(icon, image.width, image.height);
          lv_obj_set_pos(icon, 4, 4);
        }
        break;
      }
      lv_obj_t* label = lv_label_create(obj);
      lv_label_set_text(label, item->text != NULL ? item->text : "");
      lv_obj_set_style_text_color(label, lv_color_hex(CRTUI_COLOR_BUTTON_TEXT), LV_PART_MAIN);
      lv_obj_center(label);
      break;
    }
    case CRTUI_WIDGET_SLIDER:
      obj = lv_slider_create(parent);
      lv_slider_set_range(obj, item->min_value, item->max_value);
      lv_slider_set_value(obj, item->value, LV_ANIM_OFF);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_TRACK, LV_PART_MAIN);
      lv_obj_set_style_radius(obj, 4, LV_PART_MAIN);
      style_plain(obj, LV_PART_INDICATOR);
      style_fill(obj, item->enabled ? CRTUI_COLOR_SLIDER_FILL : CRTUI_COLOR_DISABLED_BG, LV_PART_INDICATOR);
      lv_obj_set_style_radius(obj, 4, LV_PART_INDICATOR);
      style_plain(obj, LV_PART_KNOB);
      style_fill(obj, CRTUI_COLOR_SLIDER_KNOB, LV_PART_KNOB);
      lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_KNOB);
      break;
    case CRTUI_WIDGET_PROGRESS:
      obj = lv_bar_create(parent);
      lv_bar_set_range(obj, item->min_value, item->max_value);
      lv_bar_set_value(obj, item->value, LV_ANIM_OFF);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_TRACK, LV_PART_MAIN);
      lv_obj_set_style_radius(obj, 4, LV_PART_MAIN);
      style_plain(obj, LV_PART_INDICATOR);
      style_fill(obj, CRTUI_COLOR_PROGRESS_FILL, LV_PART_INDICATOR);
      lv_obj_set_style_radius(obj, 4, LV_PART_INDICATOR);
      break;
    case CRTUI_WIDGET_SWITCH: {
      lv_part_t indicator_on = (lv_part_t)((int)LV_PART_INDICATOR | (int)LV_STATE_CHECKED);
      obj = lv_switch_create(parent);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_TRACK, LV_PART_MAIN);
      lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN);
      style_plain(obj, LV_PART_INDICATOR);
      lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_INDICATOR);
      lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
      style_fill(obj, item->enabled ? CRTUI_COLOR_SLIDER_FILL : CRTUI_COLOR_DISABLED_BG, indicator_on);
      style_plain(obj, LV_PART_KNOB);
      style_fill(obj, CRTUI_COLOR_SWITCH_KNOB, LV_PART_KNOB);
      lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_KNOB);
      if (item->value != 0) lv_obj_add_state(obj, LV_STATE_CHECKED);
      break;
    }
    case CRTUI_WIDGET_CHECKBOX: {
      lv_part_t indicator_on = (lv_part_t)((int)LV_PART_INDICATOR | (int)LV_STATE_CHECKED);
      obj = lv_checkbox_create(parent);
      lv_checkbox_set_text(obj, item->text != NULL ? item->text : "");
      style_plain(obj, LV_PART_MAIN);
      lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
      lv_obj_set_style_text_color(obj, lv_color_hex(CRTUI_COLOR_TEXT), LV_PART_MAIN);
      style_plain(obj, LV_PART_INDICATOR);
      style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_INDICATOR);
      lv_obj_set_style_border_width(obj, 2, LV_PART_INDICATOR);
      lv_obj_set_style_border_color(obj, lv_color_hex(CRTUI_COLOR_CHECK_BORDER), LV_PART_INDICATOR);
      lv_obj_set_style_radius(obj, 3, LV_PART_INDICATOR);
      style_fill(obj, CRTUI_COLOR_CHECK_BORDER, indicator_on);
      if (item->value != 0) lv_obj_add_state(obj, LV_STATE_CHECKED);
      break;
    }
    case CRTUI_WIDGET_TEXT_INPUT: {
      lv_part_t cursor_focused = (lv_part_t)((int)LV_PART_CURSOR | (int)LV_STATE_FOCUSED);
      obj = lv_textarea_create(parent);
      lv_textarea_set_one_line(obj, true);
      const char* display = item->text != NULL ? item->text : "";
      char composed[2 * CRTUI_MAX_TEXT_INPUT + 1];
      size_t caret = (size_t)item->caret;
      size_t selection_start = 0, selection_end = 0;
      if (item->preedit != NULL) {
        size_t length = strlen(item->preedit);
        memcpy(composed, display, caret);
        memcpy(composed + caret, item->preedit, length);
        strcpy(composed + caret + length, display + caret);
        display = composed;
        selection_start = char_index_for(display, (int32_t)caret);
        selection_end = char_index_for(display, (int32_t)(caret + length));
        if (item->preedit_cursor_end >= 0) caret += (size_t)item->preedit_cursor_end;
      }
      lv_textarea_set_text(obj, display);
      if (item->placeholder != NULL) lv_textarea_set_placeholder_text(obj, item->placeholder);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
      lv_obj_set_style_border_width(obj, 1, LV_PART_MAIN);
      lv_obj_set_style_border_color(obj, lv_color_hex(CRTUI_COLOR_INPUT_BORDER), LV_PART_MAIN);
      lv_obj_set_style_radius(obj, 4, LV_PART_MAIN);
      lv_obj_set_style_pad_left(obj, 6, LV_PART_MAIN);
      lv_obj_set_style_pad_right(obj, 6, LV_PART_MAIN);
      lv_obj_set_style_pad_top(obj, item->height > 22 ? (item->height - 22) / 2 : 0, LV_PART_MAIN);
      lv_obj_set_style_text_color(obj, lv_color_hex(CRTUI_COLOR_TEXT), LV_PART_MAIN);
      lv_obj_set_style_text_color(obj, lv_color_hex(CRTUI_COLOR_INPUT_PLACEHOLDER), LV_PART_TEXTAREA_PLACEHOLDER);
      /* A steady 2 px caret, only while the widget has the crtui focus. */
      lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_CURSOR);
      lv_obj_set_style_border_side(obj, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
      lv_obj_set_style_border_width(obj, 0, LV_PART_CURSOR);
      lv_obj_set_style_border_width(obj, 2, cursor_focused);
      lv_obj_set_style_border_color(obj, lv_color_hex(CRTUI_COLOR_TEXT), LV_PART_CURSOR);
      lv_obj_set_style_anim_duration(obj, 0, LV_PART_CURSOR);
      lv_textarea_set_cursor_pos(obj, (int32_t)char_index_for(display, (int32_t)caret));
      if (item->preedit != NULL) {
        lv_obj_t* label = lv_textarea_get_label(obj);
        lv_label_set_text_selection_start(label, (uint32_t)selection_start);
        lv_label_set_text_selection_end(label, (uint32_t)selection_end);
        if (item->preedit_cursor_end < 0) lv_obj_set_style_border_width(obj, 0, cursor_focused);
      }
      if (item->focused) lv_obj_add_state(obj, LV_STATE_FOCUSED);
      break;
    }
    case CRTUI_WIDGET_CHART: {
      obj = lv_chart_create(parent);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
      lv_obj_set_style_pad_all(obj, 4, LV_PART_MAIN);
      lv_obj_set_style_line_color(obj, lv_color_hex(CRTUI_COLOR_TRACK), LV_PART_MAIN);
      lv_obj_set_style_line_width(obj, 1, LV_PART_MAIN);
      lv_obj_set_style_line_width(obj, 2, LV_PART_ITEMS);
      lv_chart_set_type(obj, LV_CHART_TYPE_LINE);
      lv_chart_set_div_line_count(obj, 4, 4);
      if (item->chart_count != 0) {
        lv_chart_set_axis_range(obj, LV_CHART_AXIS_PRIMARY_Y, item->min_value, item->max_value);
        lv_chart_set_point_count(obj, (uint32_t)item->chart_count);
        uint32_t color = item->style.mask & CRTUI_STYLE_FOREGROUND
            ? item->style.foreground_rgb : CRTUI_COLOR_BUTTON_BG;
        lv_chart_series_t* series = lv_chart_add_series(obj, lv_color_hex(color), LV_CHART_AXIS_PRIMARY_Y);
        for (size_t i = 0; i < item->chart_count; ++i) {
          lv_chart_set_series_value_by_id(obj, series, (uint32_t)i, item->chart_points[i]);
        }
      }
      break;
    }
    case CRTUI_WIDGET_SPINNER: {
      obj = lv_arc_create(parent);
      style_plain(obj, LV_PART_MAIN);
      lv_obj_set_style_arc_color(obj, lv_color_hex(CRTUI_COLOR_TRACK), LV_PART_MAIN);
      lv_obj_set_style_arc_color(obj, lv_color_hex(CRTUI_COLOR_BUTTON_BG), LV_PART_INDICATOR);
      lv_obj_set_style_arc_width(obj, 4, LV_PART_MAIN);
      lv_obj_set_style_arc_width(obj, 4, LV_PART_INDICATOR);
      lv_obj_set_style_opa(obj, LV_OPA_TRANSP, LV_PART_KNOB);
      lv_arc_set_bg_angles(obj, 0, 360);
      lv_arc_set_angles(obj, 0, 90);
      lv_arc_set_rotation(obj, (int32_t)((int64_t)item->value * 360 / item->max_value));
      break;
    }
    case CRTUI_WIDGET_BARCODE: {
      obj = lv_obj_create(parent);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
      if (item->width > 20 && item->height > 0) {
        lv_obj_t* barcode = lv_barcode_create(obj);
        lv_barcode_set_encoding(barcode, LV_BARCODE_ENCODING_CODE128_RAW);
        lv_barcode_set_direction(barcode, LV_DIR_HOR);
        lv_obj_set_size(barcode, item->width - 20, item->height);
        if (lv_barcode_update(barcode, item->text) == LV_RESULT_OK) {
          lv_obj_center(barcode);
        } else {
          lv_obj_delete(barcode);
        }
      }
      break;
    }
    case CRTUI_WIDGET_QR_CODE: {
      obj = lv_obj_create(parent);
      style_plain(obj, LV_PART_MAIN);
      style_fill(obj, CRTUI_COLOR_INPUT_BG, LV_PART_MAIN);
      int32_t size = item->width < item->height ? item->width : item->height;
      if (size >= CRTUI_QR_MIN_SIZE) {
        lv_obj_t* qr = lv_qrcode_create(obj);
        lv_qrcode_set_size(qr, size);
        lv_qrcode_set_quiet_zone(qr, true);
        if (lv_qrcode_update(qr, item->text, (uint32_t)strlen(item->text)) == LV_RESULT_OK) {
          lv_obj_center(qr);
        } else {
          lv_obj_delete(qr);
        }
      }
      break;
    }
    case CRTUI_WIDGET_IMAGE:
      obj = render_image(backend, item, parent);
      break;
    default:
      /* SurfaceViews are final-compositor metadata, never LVGL objects: the
       * producer's pixels must not pass through this software framebuffer. */
      break;
  }
  if (obj != NULL) {
    apply_style(obj, item);
  }
  if (obj != NULL && item->focused) {
    /* The focus ring: a 2 px outline just outside the widget, drawn on the
     * main part so it follows the widget's own rounding. */
    lv_obj_set_style_outline_width(obj, 2, LV_PART_MAIN);
    lv_obj_set_style_outline_pad(obj, 1, LV_PART_MAIN);
    lv_obj_set_style_outline_color(obj, lv_color_hex(CRTUI_COLOR_FOCUS_RING), LV_PART_MAIN);
    lv_obj_set_style_outline_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
  }
  if (obj != NULL) {
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_pos(obj, item->x, item->y);
    lv_obj_set_size(obj, item->width, item->height);
    if (!item->visible) {
      lv_obj_set_hidden(obj, true);
    }
  }
  return obj;
}

static crtui_result backend_resize(crtui_lvgl_backend* backend, int32_t width, int32_t height) {
  if (backend->display != NULL && backend->width == width && backend->height == height) {
    return CRTUI_OK;
  }
  if (backend->display != NULL) {
    lv_display_delete(backend->display);
    backend->display = NULL;
  }
  release_images(backend);
  free(backend->buffer_raw);
  backend->buffer_raw = NULL;
  backend->buffer = NULL;
  size_t size = (size_t)width * (size_t)height * 4u;
  backend->buffer_raw = (uint8_t*)calloc(1, size + 64u);
  if (backend->buffer_raw == NULL) {
    return CRTUI_ERROR_IO;
  }
  backend->buffer = (uint8_t*)(((uintptr_t)backend->buffer_raw + 63u) & ~(uintptr_t)63u);
  backend->buffer_size = size;
  backend->display = lv_display_create(width, height);
  if (backend->display == NULL) {
    return CRTUI_ERROR_IO;
  }
  lv_display_set_color_format(backend->display, LV_COLOR_FORMAT_ARGB8888);
  lv_display_set_buffers(backend->display, backend->buffer, NULL, (uint32_t)size, LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(backend->display, crtui_flush);
  lv_display_set_user_data(backend->display, backend);
  backend->width = width;
  backend->height = height;
  backend->has_version = 0;
  return CRTUI_OK;
}

crtui_result crtui_lvgl_render(
    crtui_lvgl_backend** out_backend, const crtui_render_item* items, size_t count, uint64_t version, void* pixels,
    size_t stride_bytes) {
  return crtui_lvgl_render_plane(
      out_backend, items, count, version, 0, UINT32_MAX, 0, pixels, stride_bytes);
}

crtui_result crtui_lvgl_render_plane(
    crtui_lvgl_backend** out_backend, const crtui_render_item* items, size_t count, uint64_t version,
    uint32_t z_begin, uint32_t z_end, int transparent, void* pixels, size_t stride_bytes) {
  if (out_backend == NULL || items == NULL || count == 0 || pixels == NULL) {
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }
  crtui_lvgl_backend* backend = *out_backend;
  if (backend == NULL) {
    backend = (crtui_lvgl_backend*)calloc(1, sizeof(*backend));
    if (backend == NULL) {
      return CRTUI_ERROR_IO;
    }
    if (lvgl_users++ == 0) {
      lv_init();
      lv_tick_set_cb(crtui_tick_ms);
    }
    crtui_result font_result = init_fonts(backend);
    if (font_result != CRTUI_OK) {
      crtui_lvgl_backend_destroy(backend);
      return font_result;
    }
    *out_backend = backend;
  }
  crtui_result result = backend_resize(backend, items[0].width, items[0].height);
  if (result != CRTUI_OK) {
    return result;
  }
  if (!backend->has_version || backend->version != version || backend->z_begin != z_begin ||
      backend->z_end != z_end || backend->transparent != transparent) {
    lv_display_set_default(backend->display);
    lv_obj_t* screen = lv_display_get_screen_active(backend->display);
    lv_obj_clean(screen);
    release_images(backend);
    size_t images = 0;
    for (size_t i = 1; i < count; ++i) {
      if (crtui_widget_has_image(items[i].kind) && items[i].image_pixels != NULL) ++images;
    }
    if (images != 0) {
      backend->images = calloc(images, sizeof(backend->images[0]));
      backend->image_data = calloc(images, sizeof(backend->image_data[0]));
      if (backend->images == NULL || backend->image_data == NULL) {
        release_images(backend);
        backend->has_version = 0;
        return CRTUI_ERROR_IO;
      }
    }

    style_plain(screen, LV_PART_MAIN);
    lv_obj_set_style_text_font(screen, font_for(screen, CRTUI_FONT_DEFAULT), LV_PART_MAIN);
    if (!transparent && z_begin == 0 && z_end > 0) {
      style_fill(screen, CRTUI_COLOR_WINDOW_BG, LV_PART_MAIN);
    } else {
      lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, LV_PART_MAIN);
    }
    lv_obj_set_scrollable(screen, false);
    memset(backend->buffer, 0, backend->buffer_size);
    lv_obj_t** objects = (lv_obj_t**)calloc(count, sizeof(*objects));
    if (objects == NULL) {
      return CRTUI_ERROR_IO;
    }
    objects[0] = screen;
    for (size_t i = 1; i < count; ++i) {
      lv_obj_t* parent = items[i].parent >= 0 ? objects[items[i].parent] : screen;
      int is_external_surface =
          items[i].kind == CRTUI_WIDGET_SURFACE_VIEW || items[i].kind == CRTUI_WIDGET_MEDIA_VIEW;
      int in_plane = i >= z_begin && i < z_end && !is_external_surface;
      objects[i] = parent == NULL ? NULL
                                  : (in_plane ? create_object(backend, &items[i], parent)
                                              : create_placeholder(&items[i], parent));
    }
    free(objects);
    lv_obj_invalidate(screen);
    lv_refr_now(backend->display);
    backend->version = version;
    backend->z_begin = z_begin;
    backend->z_end = z_end;
    backend->transparent = transparent;
    backend->has_version = 1;
  }
  if (stride_bytes == (size_t)backend->width * 4u) {
    memcpy(pixels, backend->buffer, backend->buffer_size);
  } else {
    for (int32_t row = 0; row < backend->height; ++row) {
      memcpy((uint8_t*)pixels + (size_t)row * stride_bytes, backend->buffer + (size_t)row * backend->width * 4u,
             (size_t)backend->width * 4u);
    }
  }
  return CRTUI_OK;
}

void crtui_lvgl_backend_destroy(crtui_lvgl_backend* backend) {
  if (backend == NULL) {
    return;
  }
  if (backend->display != NULL) {
    lv_display_delete(backend->display);
  }
  release_images(backend);
  for (size_t i = 0; i < CRTUI_RENDER_FONT_COUNT; ++i) {
    if (backend->cjk_fonts[i] != NULL) lv_tiny_ttf_destroy(backend->cjk_fonts[i]);
  }
  free(backend->buffer_raw);
  free(backend);
  if (--lvgl_users == 0) {
    lv_deinit();
  }
}
