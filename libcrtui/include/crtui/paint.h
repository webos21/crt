#pragma once

#include "crtui/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct crtui_point {
  int32_t x, y;
} crtui_point;

typedef enum crtui_paint_kind {
  CRTUI_PAINT_RECT,
  CRTUI_PAINT_LINEAR_GRADIENT,
  CRTUI_PAINT_LINE,
  CRTUI_PAINT_TRIANGLE,
  CRTUI_PAINT_ARC,
  CRTUI_PAINT_TEXT,
  CRTUI_PAINT_CUBIC,
} crtui_paint_kind;

/* Canvas-local coordinates. Colors are 0xRRGGBB. Gradients run along the
 * rectangle's vertical axis and share the operation's opacity. Arc angles
 * are clockwise degrees from the positive X axis. */
typedef struct crtui_paint {
  crtui_paint_kind kind;
  uint8_t opacity;
  uint32_t rgb;
  union {
    struct { crtui_rect bounds; int32_t radius; uint32_t end_rgb; } rect;
    struct { crtui_point start, end; int32_t width; } line;
    struct { crtui_point points[3]; } triangle;
    struct { crtui_point center; int32_t radius, width, start_degrees, end_degrees; } arc;
    struct { crtui_rect bounds; const char* utf8; crtui_font font; } text;
    struct { crtui_point start, control1, control2, end; int32_t width; } cubic;
  } as;
} crtui_paint;

CRTUI_API crtui_result crtui_canvas_create(crtui_context* context, crtui_widget parent, crtui_widget* out_canvas);
/* Replace the retained, clipped drawing list. All commands and text are copied. */
CRTUI_API crtui_result crtui_canvas_set_commands(
    crtui_context* context, crtui_widget canvas, const crtui_paint* commands, size_t count);

enum {
  CRTUI_TEXT_UNDERLINE = 1u << 0,
  CRTUI_TEXT_STRIKE = 1u << 1,
};

typedef struct crtui_text_span {
  const char* utf8;
  uint32_t rgb;
  crtui_font font;
  uint32_t decorations;
} crtui_text_span;

CRTUI_API crtui_result crtui_rich_text_create(
    crtui_context* context, crtui_widget parent, crtui_widget* out_widget);
/* Replace the copied UTF-8 spans. Text wraps within the widget's assigned bounds. */
CRTUI_API crtui_result crtui_rich_text_set_spans(
    crtui_context* context, crtui_widget widget, const crtui_text_span* spans, size_t count);

typedef enum crtui_image_fit {
  CRTUI_IMAGE_STRETCH,
  CRTUI_IMAGE_CONTAIN,
  CRTUI_IMAGE_COVER,
  CRTUI_IMAGE_TILE,
} crtui_image_fit;

typedef struct crtui_image_frame {
  const void* bgra;
  size_t stride_bytes;
  uint32_t duration_ms;
} crtui_image_frame;

/* An image with button focus, pressed appearance and ACTIVATE events.
 * Configure its content with the same pixel, frame and fit APIs as Image. */
CRTUI_API crtui_result crtui_image_button_create(
    crtui_context* context, crtui_widget parent, crtui_widget* out_button);

CRTUI_API crtui_result crtui_image_set_fit(crtui_context* context, crtui_widget image, crtui_image_fit fit);
/* Copy the equally sized BGRA8888 frames and start at frame zero. Frame
 * timing advances only via crtui_context_advance(). Cycle when loop is true. */
CRTUI_API crtui_result crtui_image_set_frames(
    crtui_context* context, crtui_widget image, int32_t width, int32_t height,
    const crtui_image_frame* frames, size_t count, int loop);

/* Decode and copy an in-memory uncompressed, bottom-up or top-down
 * 24/32-bit Windows BMP into the ordinary CRT image model. */
CRTUI_API crtui_result crtui_image_set_bmp(
    crtui_context* context, crtui_widget image, const void* bytes, size_t size);

typedef enum crtui_image_format {
  CRTUI_IMAGE_PNG,
  CRTUI_IMAGE_JPEG,
  CRTUI_IMAGE_BMP,
  CRTUI_IMAGE_GIF,
} crtui_image_format;

/* Decode a bounded in-memory image and replace the model only on success.
 * PNG, baseline JPEG and GIF require the configured renderer. BMP is
 * available in a headless build. GIF starts at frame zero and honors image
 * delays and the loop extension on the CRT clock. Images are limited to
 * 4096 × 4096. GIF additionally uses the image sequence limits. */
CRTUI_API crtui_result crtui_image_set_encoded(
    crtui_context* context, crtui_widget image, crtui_image_format format, const void* bytes, size_t size);

typedef enum crtui_motion_property {
  CRTUI_MOTION_X,
  CRTUI_MOTION_Y,
  CRTUI_MOTION_OPACITY,
} crtui_motion_property;

typedef enum crtui_easing {
  CRTUI_EASE_LINEAR,
  CRTUI_EASE_IN_OUT,
} crtui_easing;

/* Replace the animation for one property and set its starting value.
 * X/Y animate the position request, which has an effect in a free layout.
 * Opacity values are in [0, 255]. Duration is in milliseconds. */
CRTUI_API crtui_result crtui_widget_animate(
    crtui_context* context, crtui_widget widget, crtui_motion_property property,
    int32_t from, int32_t to, uint32_t duration_ms, crtui_easing easing);
CRTUI_API crtui_result crtui_widget_cancel_animation(
    crtui_context* context, crtui_widget widget, crtui_motion_property property);
/* Advance all animations on the UI thread by an explicit elapsed time. */
CRTUI_API crtui_result crtui_context_advance(crtui_context* context, uint32_t elapsed_ms);

/* Render and allocate an owned BGRA8888 screenshot of the software scene.
 * Surface views are still compositor inputs. Release the buffer with free(). */
CRTUI_API crtui_result crtui_window_snapshot(
    crtui_context* context, crtui_window window, void** out_bgra,
    int32_t* out_width, int32_t* out_height, size_t* out_stride);

#ifdef __cplusplus
}
#endif
