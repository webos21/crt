/* Private, bounded adapters for PNG and baseline JPEG. Both return CRT-owned
 * straight-alpha BGRA8888 storage. No decoder type crosses the model seam. */

#include "render_tree.h"

#include <lvgl/lvgl.h>
#include <libs/lodepng/lodepng.h>
#include <libs/tjpgd/tjpgd.h>

#include <stdlib.h>
#include <string.h>

crtui_result crtui_decode_png(
    const void* bytes, size_t size, uint8_t** out_pixels, int32_t* out_width, int32_t* out_height) {
  LodePNGState state;
  lodepng_state_init(&state);
  unsigned w = 0, h = 0;
  unsigned error = lodepng_inspect(&w, &h, &state, bytes, size);
  if (error != 0 || w == 0 || h == 0 || w > CRTUI_IMAGE_MAX_SIDE || h > CRTUI_IMAGE_MAX_SIDE) {
    lodepng_state_cleanup(&state);
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }
  state.info_raw.colortype = LCT_RGBA;
  state.info_raw.bitdepth = 8;
  state.decoder.read_text_chunks = 0;
  state.decoder.zlibsettings.max_output_size = ((size_t)w * 8 + 7) * h;
  unsigned char* rgba = NULL;
  error = lodepng_decode(&rgba, &w, &h, &state, bytes, size);
  lodepng_state_cleanup(&state);
  if (error != 0) {
    lv_free(rgba);
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }

  size_t total = (size_t)w * h * 4;
  uint8_t* bgra = malloc(total);
  if (bgra == NULL) {
    lv_free(rgba);
    return CRTUI_ERROR_IO;
  }
  for (size_t i = 0; i < total; i += 4) {
    bgra[i] = rgba[i + 2];
    bgra[i + 1] = rgba[i + 1];
    bgra[i + 2] = rgba[i];
    bgra[i + 3] = rgba[i + 3];
  }
  lv_free(rgba);
  *out_pixels = bgra;
  *out_width = (int32_t)w;
  *out_height = (int32_t)h;
  return CRTUI_OK;
}

typedef struct crtui_jpeg_stream {
  const uint8_t* next;
  size_t remaining;
  uint8_t* pixels;
} crtui_jpeg_stream;

static size_t read_jpeg(JDEC* decoder, uint8_t* dst, size_t count) {
  crtui_jpeg_stream* stream = decoder->device;
  if (count > stream->remaining) count = stream->remaining;
  if (dst != NULL) memcpy(dst, stream->next, count);
  stream->next += count;
  stream->remaining -= count;
  return count;
}

static int write_jpeg(JDEC* decoder, void* decoded, JRECT* bounds) {
  crtui_jpeg_stream* stream = decoder->device;
  if (bounds->left > bounds->right || bounds->top > bounds->bottom ||
      bounds->right >= decoder->width || bounds->bottom >= decoder->height) return 0;
  const uint8_t* bgr = decoded;
  /* The pinned LVGL port of TJpgDec writes B, G, R for JD_FORMAT 0. */
  for (unsigned y = bounds->top; y <= bounds->bottom; ++y) {
    uint8_t* dst = stream->pixels + ((size_t)y * decoder->width + bounds->left) * 4;
    for (unsigned x = bounds->left; x <= bounds->right; ++x, bgr += 3, dst += 4) {
      memcpy(dst, bgr, 3);
      dst[3] = 255;
    }
  }
  return 1;
}

crtui_result crtui_decode_jpeg(
    const void* bytes, size_t size, uint8_t** out_pixels, int32_t* out_width, int32_t* out_height) {
  crtui_jpeg_stream stream = {bytes, size, NULL};
  uint64_t work[512];
  JDEC decoder;
  JRESULT status = jd_prepare(&decoder, read_jpeg, work, sizeof(work), &stream);
  if (status == JDR_FMT2 || status == JDR_FMT3) return CRTUI_ERROR_UNSUPPORTED;
  if (status != JDR_OK || decoder.width == 0 || decoder.height == 0 ||
      decoder.width > CRTUI_IMAGE_MAX_SIDE || decoder.height > CRTUI_IMAGE_MAX_SIDE) {
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }
  stream.pixels = malloc((size_t)decoder.width * decoder.height * 4);
  if (stream.pixels == NULL) return CRTUI_ERROR_IO;
  status = jd_decomp(&decoder, write_jpeg, 0);
  if (status != JDR_OK) {
    free(stream.pixels);
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }
  *out_pixels = stream.pixels;
  *out_width = decoder.width;
  *out_height = decoder.height;
  return CRTUI_OK;
}
