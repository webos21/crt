#include "crtui/mesh.h"

#include <stdlib.h>

typedef struct crtui_screen_vertex {
  double x, y, z;
} crtui_screen_vertex;

typedef struct crtui_mesh_buffer {
  uint32_t* pixels;
  float* depth;
  int32_t width, height;
} crtui_mesh_buffer;

static crtui_screen_vertex project(crtui_mesh_vertex vertex, int32_t width, int32_t height) {
  return (crtui_screen_vertex){
    .x = (1.0 + vertex.x) * width * 0.5,
    .y = (1.0 - vertex.y) * height * 0.5,
    .z = vertex.z,
  };
}

static double edge(crtui_screen_vertex a, crtui_screen_vertex b, double x, double y) {
  return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

static double minimum(double a, double b) { return a < b ? a : b; }
static double maximum(double a, double b) { return a > b ? a : b; }

static void draw_triangle(
    const crtui_mesh_buffer* target, crtui_screen_vertex a, crtui_screen_vertex b,
    crtui_screen_vertex c, uint32_t rgb) {
  double area = edge(a, b, c.x, c.y);
  if (area == 0.0) return;
  if (area < 0.0) {
    crtui_screen_vertex vertex = b;
    b = c;
    c = vertex;
    area = -area;
  }

  int32_t left = (int32_t)minimum(a.x, minimum(b.x, c.x));
  int32_t top = (int32_t)minimum(a.y, minimum(b.y, c.y));
  int32_t right = (int32_t)minimum(target->width, maximum(a.x, maximum(b.x, c.x)) + 1.0);
  int32_t bottom = (int32_t)minimum(target->height, maximum(a.y, maximum(b.y, c.y)) + 1.0);
  for (int32_t y = top; y < bottom; ++y) {
    for (int32_t x = left; x < right; ++x) {
      double wa = edge(b, c, x + 0.5, y + 0.5);
      double wb = edge(c, a, x + 0.5, y + 0.5);
      double wc = edge(a, b, x + 0.5, y + 0.5);
      if (wa < 0.0 || wb < 0.0 || wc < 0.0) continue;
      float z = (float)((wa * a.z + wb * b.z + wc * c.z) / area);
      size_t pixel = (size_t)y * target->width + x;
      if (z >= target->depth[pixel]) continue;
      target->depth[pixel] = z;
      target->pixels[pixel] = rgb | 0xFF000000u;
    }
  }
}

crtui_result crtui_image_set_mesh(
    crtui_context* context, crtui_widget image, int32_t width, int32_t height,
    const crtui_mesh_vertex* vertices, size_t vertex_count,
    const crtui_mesh_triangle* triangles, size_t triangle_count) {
  if (width <= 0 || width > 2048 || height <= 0 || height > 2048 || vertices == NULL ||
      vertex_count < 3 || vertex_count > 4096 || triangles == NULL || triangle_count == 0 ||
      triangle_count > 4096 || (uint64_t)width * height * triangle_count > 128u * 1024u * 1024u) {
    return CRTUI_ERROR_INVALID_ARGUMENT;
  }
  crtui_widget_kind kind;
  crtui_result result = crtui_widget_get_kind(context, image, &kind);
  if (result != CRTUI_OK) return result;
  if (kind != CRTUI_WIDGET_IMAGE && kind != CRTUI_WIDGET_IMAGE_BUTTON) return CRTUI_ERROR_INVALID_ARGUMENT;

  for (size_t i = 0; i < vertex_count; ++i) {
    crtui_mesh_vertex v = vertices[i];
    if (!(v.x >= -1.0f && v.x <= 1.0f && v.y >= -1.0f && v.y <= 1.0f && v.z >= 0.0f && v.z <= 1.0f)) {
      return CRTUI_ERROR_INVALID_ARGUMENT;
    }
  }
  for (size_t i = 0; i < triangle_count; ++i) {
    const crtui_mesh_triangle* triangle = &triangles[i];
    if (triangle->vertices[0] >= vertex_count || triangle->vertices[1] >= vertex_count ||
        triangle->vertices[2] >= vertex_count || triangle->rgb > 0xFFFFFFu) return CRTUI_ERROR_INVALID_ARGUMENT;
  }

  size_t count = (size_t)width * height;
  crtui_mesh_buffer target = {calloc(count, sizeof(uint32_t)), malloc(count * sizeof(float)), width, height};
  if (target.pixels == NULL || target.depth == NULL) {
    free(target.pixels);
    free(target.depth);
    return CRTUI_ERROR_IO;
  }
  for (size_t i = 0; i < count; ++i) target.depth[i] = 2.0f;
  for (size_t i = 0; i < triangle_count; ++i) {
    const crtui_mesh_triangle* face = &triangles[i];
    draw_triangle(&target, project(vertices[face->vertices[0]], width, height),
                  project(vertices[face->vertices[1]], width, height),
                  project(vertices[face->vertices[2]], width, height), face->rgb);
  }

  result = crtui_image_set_pixels(context, image, target.pixels, width, height, (size_t)width * 4);
  free(target.pixels);
  free(target.depth);
  return result;
}
