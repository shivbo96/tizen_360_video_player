#ifndef GL_SPHERE_RENDERER_H_
#define GL_SPHERE_RENDERER_H_

#include <GLES2/gl2.h>

#include <cstdint>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
// GlSphereRenderer
//
// Generates an inside-out UV sphere mesh (equirectangular mapping) and draws
// it every frame with the provided OpenGL ES 2.0 texture handle.
//
// Coordinate convention (matches tvOS / SceneKit plugin):
//   • Yaw   (horizontal pan) rotates around the Y axis.
//   • Pitch (vertical  tilt) rotates around the X axis.
//   • Field-of-view is fixed at 65°.
// ─────────────────────────────────────────────────────────────────────────────
class GlSphereRenderer {
 public:
  GlSphereRenderer();
  ~GlSphereRenderer();

  // Non-copyable / non-movable
  GlSphereRenderer(const GlSphereRenderer &) = delete;
  GlSphereRenderer &operator=(const GlSphereRenderer &) = delete;

  // Call once after an EGL context is current.
  bool Init(int viewport_width, int viewport_height);

  // Call when the surface size changes.
  void Resize(int width, int height);

  // Draw one frame.
  // [texture_id]: GL texture object containing the current video frame.
  // [yaw_rad]:    camera yaw   in radians (positive = look right).
  // [pitch_rad]:  camera pitch in radians (positive = look up), clamped ±89°.
  void DrawFrame(GLuint texture_id, float yaw_rad, float pitch_rad);

  // Release GL resources. Must be called while the EGL context is current.
  void Destroy();

 private:
  bool BuildShaders();
  void BuildMesh(int lat_bands, int lon_bands);
  void BuildMatrices(float yaw_rad, float pitch_rad);

  // ── GL objects ──
  GLuint program_         = 0;
  GLuint vbo_vertices_    = 0;  // interleaved (x,y,z,u,v)
  GLuint vbo_indices_     = 0;
  GLuint index_count_     = 0;

  // ── Uniform / attribute locations ──
  GLint  attr_position_   = -1;
  GLint  attr_texcoord_   = -1;
  GLint  uni_mvp_         = -1;
  GLint  uni_texture_     = -1;

  // ── Viewport ──
  int viewport_width_     = 0;
  int viewport_height_    = 0;
};

#endif  // GL_SPHERE_RENDERER_H_
