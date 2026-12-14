#include "crtui/vector.h"
#include "crtui/paint.h"

#include <cstdio>
#include <cstring>

static const char svg[] =
    "<svg xmlns='http://www.w3.org/2000/svg' width='32' height='32' viewBox='0 0 32 32'>"
    "<rect x='0' y='0' width='32' height='32' fill='#cc3322'/></svg>";

static const char lottie[] = R"({
  "v":"5.9.0","fr":20,"ip":0,"op":20,"w":32,"h":32,"nm":"CRT",
  "assets":[],"layers":[{"ty":4,"ind":1,"nm":"Square","sr":1,"ip":0,"op":20,"st":0,
  "ks":{"o":{"a":0,"k":100},"r":{"a":0,"k":0},"a":{"a":0,"k":[0,0,0]},
    "p":{"a":1,"k":[{"t":0,"s":[8,16,0],"e":[24,16,0],"i":{"x":[1],"y":[1]},
                      "o":{"x":[0],"y":[0]}},{"t":19,"s":[24,16,0]}]},
    "s":{"a":0,"k":[100,100,100]}},
  "shapes":[{"ty":"rc","d":1,"p":{"a":0,"k":[0,0]},"s":{"a":0,"k":[8,8]},"r":{"a":0,"k":0}},
    {"ty":"fl","c":{"a":0,"k":[0,0,1,1]},"o":{"a":0,"k":100},"r":1}]}]
})";

static const char file_svg[] =
    "<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16'>"
    "<image href='file:///external.png'/></svg>";

static uint32_t rgb_at(const uint8_t* pixels, int x, int y) {
  const uint8_t* pixel = pixels + (y * 32 + x) * 4;
  return (uint32_t)pixel[2] << 16 | (uint32_t)pixel[1] << 8 | pixel[0];
}

#define CHECK(expression) do { \
  if (!(expression)) { std::fprintf(stderr, "vector test failed at %d: %s\n", __LINE__, #expression); return 1; } \
} while (0)

extern "C" int main() {
  crtui_context* context{};
  crtui_window win{};
  crtui_widget image{};
  uint8_t pixels[32 * 32 * 4];
  CHECK(crtui_context_create(&context) == CRTUI_OK);
  CHECK(crtui_window_create(context, &win) == CRTUI_OK);
  CHECK(crtui_window_set_size(context, win, 32, 32, 1) == CRTUI_OK);
  CHECK(crtui_image_create(context, win, &image) == CRTUI_OK);
  CHECK(crtui_image_set_vector(context, image, CRTUI_VECTOR_SVG, svg, sizeof(svg) - 1, 32, 32, 0) == CRTUI_OK);
  CHECK(crtui_image_set_vector(context, image, CRTUI_VECTOR_SVG, file_svg, sizeof(file_svg) - 1, 32, 32, 0) ==
        CRTUI_ERROR_INVALID_ARGUMENT);
  CHECK(crtui_window_render(context, win, pixels, 128, 32, 32) == CRTUI_OK);
  CHECK(rgb_at(pixels, 16, 16) == 0xCC3322);
  CHECK(crtui_image_set_vector(context, image, CRTUI_VECTOR_LOTTIE, lottie, sizeof(lottie) - 1, 32, 32, 1) == CRTUI_OK);
  CHECK(crtui_window_render(context, win, pixels, 128, 32, 32) == CRTUI_OK);
  CHECK(rgb_at(pixels, 8, 16) == 0x0000FF);
  CHECK(crtui_context_advance(context, 950) == CRTUI_OK);
  CHECK(crtui_window_render(context, win, pixels, 128, 32, 32) == CRTUI_OK);
  CHECK(rgb_at(pixels, 24, 16) == 0x0000FF && rgb_at(pixels, 8, 16) != 0x0000FF);
  CHECK(crtui_context_advance(context, 50) == CRTUI_OK);
  CHECK(crtui_window_render(context, win, pixels, 128, 32, 32) == CRTUI_OK);
  CHECK(rgb_at(pixels, 8, 16) == 0x0000FF);
  CHECK(crtui_context_destroy(context) == CRTUI_OK);
  std::puts("crtui_vector_test: ok svg=pass lottie=pass playback=pass");
  return 0;
}
