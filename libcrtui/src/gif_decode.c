/* The private GIF decoder supplies palette indices; CRT owns frame storage,
 * disposal, repeat counts and time. */
#include "widget_content.h"
#include "render_tree.h"

#include <lvgl/lvgl.h>
#include <libs/gif/AnimatedGIF.h>

#include <stdlib.h>
#include <string.h>

typedef struct crtui_gif_frame {
  uint16_t x, y, width, height;
  uint16_t delay;
  int transparent;
  unsigned disposal;
} crtui_gif_frame;

typedef struct crtui_gif_info {
  uint16_t width, height;
  uint8_t background[4];
  uint32_t repeats;
  size_t count;
  crtui_gif_frame frames[CRTUI_MAX_IMAGE_FRAMES];
} crtui_gif_info;

static uint16_t gif_word(const uint8_t* bytes) {
  return (uint16_t)(bytes[0] | (uint16_t)bytes[1] << 8);
}

static int skip_blocks(const uint8_t* bytes, size_t size, size_t* position) {
  while (*position < size) {
    unsigned length = bytes[(*position)++];
    if (length == 0) return 1;
    if (length > size - *position) return 0;
    *position += length;
  }
  return 0;
}

static size_t palette_entries(uint8_t flags) { return (size_t)2 << (flags & 7); }

static int gif_header(const uint8_t* bytes, size_t size, crtui_gif_info* info, size_t* position) {
  if (size < 14 || (memcmp(bytes, "GIF87a", 6) != 0 && memcmp(bytes, "GIF89a", 6) != 0)) return 0;
  info->width = gif_word(bytes + 6);
  info->height = gif_word(bytes + 8);
  if (info->width == 0 || info->height == 0 || info->width > CRTUI_IMAGE_MAX_SIDE ||
      info->height > CRTUI_IMAGE_MAX_SIDE) return 0;

  *position = 13;
  if (bytes[10] & 0x80) {
    size_t colors = palette_entries(bytes[10]);
    if (colors * 3 > size - *position) return 0;
    if (bytes[11] < colors) {
      const uint8_t* color = bytes + *position + bytes[11] * 3;
      info->background[0] = color[2];
      info->background[1] = color[1];
      info->background[2] = color[0];
      info->background[3] = 255;
    }
    *position += colors * 3;
  }
  return 1;
}

static int gif_scan(const uint8_t* bytes, size_t size, crtui_gif_info* info) {
  size_t position;
  if (!gif_header(bytes, size, info, &position)) return 0;
  crtui_gif_frame frame = {0};
  while (position < size) {
    const uint8_t tag = bytes[position++];
    if (tag == 0x3b) return info->count != 0 && position == size;
    if (tag == 0x21) {
      if (position == size) return 0;
      const uint8_t extension = bytes[position++];
      if (extension == 0xf9) {
        if (size - position < 6 || bytes[position] != 4 || bytes[position + 5] != 0) return 0;
        frame.transparent = bytes[position + 1] & 1;
        frame.disposal = (bytes[position + 1] >> 2) & 7;
        frame.delay = gif_word(bytes + position + 2);
      } else if (extension == 0xff && size - position >= 17 && bytes[position] == 11 &&
                 (memcmp(bytes + position + 1, "NETSCAPE2.0", 11) == 0 ||
                  memcmp(bytes + position + 1, "ANIMEXTS1.0", 11) == 0) &&
                 bytes[position + 12] == 3 && bytes[position + 13] == 1) {
        uint16_t loops = gif_word(bytes + position + 14);
        info->repeats = loops == 0 ? UINT32_MAX : loops;
      } else if (extension == 0x01) {
        /* Plain Text Extensions need a font and are outside the image model. */
        return 0;
      }
      if (!skip_blocks(bytes, size, &position)) return 0;
      continue;
    }
    if (tag != 0x2c || size - position < 10 || info->count == CRTUI_MAX_IMAGE_FRAMES) return 0;
    frame.x = gif_word(bytes + position);
    frame.y = gif_word(bytes + position + 2);
    frame.width = gif_word(bytes + position + 4);
    frame.height = gif_word(bytes + position + 6);
    uint8_t flags = bytes[position + 8];
    position += 9;
    if (frame.width == 0 || frame.height == 0 || frame.x + frame.width > info->width ||
        frame.y + frame.height > info->height || frame.disposal > 3 ||
        !(flags & 0x80 || bytes[10] & 0x80)) return 0;
    if (flags & 0x80) {
      size_t table_bytes = palette_entries(flags) * 3;
      if (table_bytes >= size - position) return 0;
      position += table_bytes;
    }
    if (bytes[position] < 2 || bytes[position] > 8) return 0;
    ++position;
    if (!skip_blocks(bytes, size, &position)) return 0;
    info->frames[info->count++] = frame;
    frame = (crtui_gif_frame){0};
  }
  return 0;
}

typedef struct crtui_gif_decode {
  const crtui_gif_frame* frame;
  uint8_t* pixels;
  int32_t width;
  int32_t rows;
} crtui_gif_decode;

static void gif_row(GIFDRAW* draw) {
  crtui_gif_decode* state = draw->pUser;
  const crtui_gif_frame* frame = state->frame;
  if (draw->iX != frame->x || draw->iY != frame->y || draw->iWidth != frame->width ||
      draw->y < 0 || draw->y >= frame->height) return;
  ++state->rows;

  uint8_t* dst = state->pixels + ((size_t)(frame->y + draw->y) * state->width + frame->x) * 4;
  for (int32_t x = 0; x < frame->width; ++x, dst += 4) {
    uint8_t index = draw->pPixels[x];
    if (draw->ucHasTransparency && index == draw->ucTransparent) continue;
    const uint8_t* color = draw->pPalette24 + index * 3;
    dst[0] = color[2];
    dst[1] = color[1];
    dst[2] = color[0];
    dst[3] = 255;
  }
}

static void gif_fill(uint8_t* pixels, int32_t width, const crtui_gif_frame* frame, const uint8_t* color) {
  for (int32_t y = frame->y; y < frame->y + frame->height; ++y) {
    uint8_t* row = pixels + ((size_t)y * width + frame->x) * 4;
    for (int32_t x = 0; x < frame->width; ++x) memcpy(row + (size_t)x * 4, color, 4);
  }
}

crtui_result crtui_decode_gif(
    const void* bytes, size_t size, crtui_image_sequence** out_images, int32_t* out_width, int32_t* out_height) {
  crtui_gif_info info = {0};
  if (!gif_scan(bytes, size, &info)) return CRTUI_ERROR_INVALID_ARGUMENT;
  size_t frame_bytes = (size_t)info.width * info.height * 4;
  if (frame_bytes * info.count > CRTUI_MAX_IMAGE_SEQUENCE_BYTES) return CRTUI_ERROR_INVALID_ARGUMENT;
  crtui_image_sequence* images = calloc(1, sizeof(*images) + info.count * sizeof(images->frames[0]));
  GIFIMAGE* decoder = malloc(sizeof(*decoder));
  uint8_t* pixels = calloc(1, frame_bytes);
  if (images == NULL || decoder == NULL || pixels == NULL) {
    free(images);
    free(decoder);
    free(pixels);
    return CRTUI_ERROR_IO;
  }
  images->count = info.count;
  images->repeats = info.repeats;
  GIF_begin(decoder, GIF_PALETTE_RGB888);
  crtui_result result = CRTUI_ERROR_INVALID_ARGUMENT;
  if (GIF_openRAM(decoder, (uint8_t*)bytes, (int)size, gif_row)) {
    const crtui_gif_frame canvas = {.width = info.width, .height = info.height};
    const uint8_t clear[4] = {0};
    if (!info.frames[0].transparent) gif_fill(pixels, info.width, &canvas, info.background);
    uint8_t* restore = NULL;
    uint32_t end = 0;
    result = CRTUI_OK;
    for (size_t i = 0; i < info.count; ++i) {
      const crtui_gif_frame* frame = &info.frames[i];
      if (frame->disposal == 3) {
        if (restore == NULL) restore = malloc(frame_bytes);
        if (restore == NULL) {
          result = CRTUI_ERROR_IO;
          break;
        }
        memcpy(restore, pixels, frame_bytes);
      }

      crtui_gif_decode state = {frame, pixels, info.width, 0};
      GIF_playFrame(decoder, NULL, &state);
      if (GIF_getLastError(decoder) != GIF_SUCCESS || state.rows != frame->height) {
        result = CRTUI_ERROR_INVALID_ARGUMENT;
        break;
      }

      uint8_t* copy = malloc(frame_bytes);
      if (copy == NULL) {
        result = CRTUI_ERROR_IO;
        break;
      }
      memcpy(copy, pixels, frame_bytes);
      end += frame->delay != 0 ? (uint32_t)frame->delay * 10 : 10;
      images->frames[i] = (crtui_image_frame_data){copy, end};
      if (frame->disposal == 2) gif_fill(pixels, info.width, frame, frame->transparent ? clear : info.background);
      if (frame->disposal == 3) memcpy(pixels, restore, frame_bytes);
    }
    free(restore);
    GIF_close(decoder);
  }
  free(decoder);
  free(pixels);
  if (result != CRTUI_OK) {
    crtui_image_sequence_free(images);
    return result;
  }
  *out_width = info.width;
  *out_height = info.height;
  *out_images = images;
  return CRTUI_OK;
}
