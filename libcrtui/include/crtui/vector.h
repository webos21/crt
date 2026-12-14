#pragma once

#include "crtui/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum crtui_vector_format {
  CRTUI_VECTOR_SVG,
  CRTUI_VECTOR_LOTTIE,
} crtui_vector_format;

/* Available in libcrtui_vector.a with the CRT C++ runtime. Rasterize an
 * in-memory, self-contained vector asset into an Image or ImageButton.
 * Lottie plays on the CRT clock and repeats if loop is nonzero. External
 * resources and embedded image assets are unsupported. Dimensions are
 * limited to 2048 × 2048 and frame storage to 64 MiB. */
crtui_result crtui_image_set_vector(
    crtui_context* context, crtui_widget image, crtui_vector_format format,
    const void* bytes, size_t size, int32_t width, int32_t height, int loop);

#ifdef __cplusplus
}
#endif
