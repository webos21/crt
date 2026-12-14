#pragma once

#include "crtui/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct crtui_mesh_vertex {
  float x, y, z;
} crtui_mesh_vertex;

typedef struct crtui_mesh_triangle {
  uint32_t vertices[3];
  uint32_t rgb;
} crtui_mesh_triangle;

/* Rasterize an indexed, flat-colored mesh into an Image or ImageButton.
 * Positions are already projected. X and Y are in [-1, 1], Y points up,
 * and depth is in [0, 1], with 0 nearest. The application owns projection
 * and clipping to the view volume. The background is transparent.
 * The renderer accepts up to 4096 vertices and 4096 triangles, images up to
 * 2048 × 2048, and at most 128 Mi pixel-triangle pairs per call. */
CRTUI_API crtui_result crtui_image_set_mesh(
    crtui_context* context, crtui_widget image, int32_t width, int32_t height,
    const crtui_mesh_vertex* vertices, size_t vertex_count,
    const crtui_mesh_triangle* triangles, size_t triangle_count);

#ifdef __cplusplus
}
#endif
