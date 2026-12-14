#include "crtui/paint.h"
#include "crtui/vector.h"

#include <thorvg_capi.h>

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { CRTUI_VECTOR_MAX_FRAMES = 256 };

static pthread_mutex_t engine_mutex = PTHREAD_MUTEX_INITIALIZER;

static int space(char c) { return c == ' ' || c == '\r' || c == '\n' || c == '\t'; }

static int svg_is_self_contained(const char* bytes) {
  /* The pinned SVG loader opens image paths for image elements. The vector
   * contract accepts local shape references, and reserves image elements. */
  const char* tag = bytes;
  while ((tag = strchr(tag, '<')) != NULL) {
    ++tag;
    while (space(*tag)) ++tag;
    const char* name = tag;
    while (*tag != '\0' && !space(*tag) && *tag != '>' && *tag != '/') {
      if (*tag == ':') name = tag + 1;
      ++tag;
    }
    if ((size_t)(tag - name) == 5 && memcmp(name, "image", 5) == 0) return 0;
  }
  return 1;
}

static int lottie_is_self_contained(const char* bytes) {
  /* ThorVG reads Lottie image resource paths from string-valued p/u keys.
   * Shape positions also use p, with a structured value. */
  const char* cursor = bytes;
  while ((cursor = strchr(cursor, '"')) != NULL) {
    const char* start = ++cursor;
    int escaped = 0;
    while (*cursor != '\0' && *cursor != '"') {
      if (*cursor == '\\' && cursor[1] != '\0') {
        escaped = 1;
        ++cursor;
      }
      ++cursor;
    }
    if (*cursor == '\0') return 0;
    size_t length = (size_t)(cursor - start);
    ++cursor;
    while (space(*cursor)) ++cursor;
    if (*cursor != ':') continue;
    ++cursor;
    while (space(*cursor)) ++cursor;
    if (escaped || (length == 1 && (*start == 'p' || *start == 'u') && *cursor == '"')) return 0;
  }
  return 1;
}

static crtui_result draw_vector_frames(
    crtui_context* context, crtui_widget image, crtui_vector_format format,
    const char* bytes, size_t size, int32_t width, int32_t height, int loop) {
  Tvg_Animation* animation = format == CRTUI_VECTOR_LOTTIE ? tvg_animation_new() : NULL;
  if (format == CRTUI_VECTOR_LOTTIE && animation == NULL) return CRTUI_ERROR_IO;
  Tvg_Paint* picture = animation != NULL ? tvg_animation_get_picture(animation) : tvg_picture_new();
  if (picture == NULL) {
    if (animation != NULL) tvg_animation_del(animation);
    return CRTUI_ERROR_IO;
  }
  Tvg_Canvas* canvas = NULL;
  uint8_t* data = NULL;
  int attached = 0;
  crtui_result result = CRTUI_ERROR_INVALID_ARGUMENT;
  if (tvg_picture_load_data(picture, bytes, (uint32_t)size, animation != NULL ? "lottie" : "svg", true) !=
      TVG_RESULT_SUCCESS) goto done;
  if (tvg_picture_set_size(picture, (float)width, (float)height) != TVG_RESULT_SUCCESS) goto done;

  size_t frame_bytes = (size_t)width * height * 4;
  size_t count = 1;
  float total_frames = 1.0f;
  uint32_t duration_ms = 1;
  if (animation != NULL) {
    float duration;
    if (tvg_animation_get_total_frame(animation, &total_frames) != TVG_RESULT_SUCCESS ||
        tvg_animation_get_duration(animation, &duration) != TVG_RESULT_SUCCESS ||
        !(total_frames >= 1.0f && total_frames <= 100000.0f && duration >= 0.001f && duration <= 600.0f)) goto done;
    duration_ms = (uint32_t)(duration * 1000.0f + 0.5f);
    count = total_frames < CRTUI_VECTOR_MAX_FRAMES ? (size_t)total_frames : CRTUI_VECTOR_MAX_FRAMES;
    if (count > duration_ms) count = duration_ms;
    size_t storage_frames = (64u * 1024u * 1024u) / frame_bytes;
    if (count > storage_frames) count = storage_frames;
  }
  data = calloc(count, frame_bytes);
  canvas = tvg_swcanvas_create();
  if (data == NULL || canvas == NULL) {
    result = CRTUI_ERROR_IO;
    goto done;
  }

  crtui_image_frame frames[CRTUI_VECTOR_MAX_FRAMES];
  uint32_t previous = 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t* pixels = data + i * frame_bytes;
    if (tvg_swcanvas_set_target(canvas, (uint32_t*)pixels, (uint32_t)width, (uint32_t)width,
                                (uint32_t)height, TVG_COLORSPACE_ARGB8888S) != TVG_RESULT_SUCCESS) goto done;
    if (!attached) {
      if (tvg_canvas_push(canvas, picture) != TVG_RESULT_SUCCESS) goto done;
      attached = 1;
    }
    if (animation != NULL && i != 0 &&
        tvg_animation_set_frame(animation, (float)i * total_frames / (float)count) != TVG_RESULT_SUCCESS) goto done;
    if (tvg_canvas_update(canvas) != TVG_RESULT_SUCCESS || tvg_canvas_draw(canvas) != TVG_RESULT_SUCCESS ||
        tvg_canvas_sync(canvas) != TVG_RESULT_SUCCESS) goto done;
    uint32_t end = (uint32_t)((i + 1) * duration_ms / count);
    frames[i] = (crtui_image_frame){pixels, (size_t)width * 4, end - previous};
    previous = end;
  }
  result = animation != NULL
      ? crtui_image_set_frames(context, image, width, height, frames, count, loop)
      : crtui_image_set_pixels(context, image, data, width, height, (size_t)width * 4);

done:
  if (canvas != NULL) tvg_canvas_destroy(canvas);
  if (animation != NULL) tvg_animation_del(animation);
  else if (!attached) tvg_paint_del(picture);
  free(data);
  return result;
}

crtui_result crtui_image_set_vector(
    crtui_context* context, crtui_widget image, crtui_vector_format format,
    const void* bytes, size_t size, int32_t width, int32_t height, int loop) {
  if (bytes == NULL || size == 0 || size > 4u * 1024u * 1024u || width <= 0 || width > 2048 ||
      height <= 0 || height > 2048 || (format != CRTUI_VECTOR_SVG && format != CRTUI_VECTOR_LOTTIE) ||
      memchr(bytes, '\0', size) != NULL) return CRTUI_ERROR_INVALID_ARGUMENT;
  crtui_widget_kind kind;
  crtui_result result = crtui_widget_get_kind(context, image, &kind);
  if (result != CRTUI_OK) return result;
  if (kind != CRTUI_WIDGET_IMAGE && kind != CRTUI_WIDGET_IMAGE_BUTTON) return CRTUI_ERROR_INVALID_ARGUMENT;

  char* input = malloc(size + 1);
  if (input == NULL) return CRTUI_ERROR_IO;
  memcpy(input, bytes, size);
  input[size] = '\0';
  int valid = format == CRTUI_VECTOR_SVG ? svg_is_self_contained(input) : lottie_is_self_contained(input);
  result = CRTUI_ERROR_INVALID_ARGUMENT;
  if (valid) {
    pthread_mutex_lock(&engine_mutex);
    if (tvg_engine_init(TVG_ENGINE_SW, 0) == TVG_RESULT_SUCCESS) {
      result = draw_vector_frames(context, image, format, input, size, width, height, loop);
      tvg_engine_term(TVG_ENGINE_SW);
    } else {
      result = CRTUI_ERROR_IO;
    }
    pthread_mutex_unlock(&engine_mutex);
  }
  free(input);
  return result;
}
