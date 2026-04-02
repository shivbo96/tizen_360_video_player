#include "gl_sphere_renderer.h"

#include <GLES2/gl2.h>

#include <cmath>
#include <cstring>
#include <dlog.h>
#include <vector>

#define LOG_TAG "Tizen360Renderer"
#define LOGI(...) dlog_print(DLOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) dlog_print(DLOG_ERROR, LOG_TAG, __VA_ARGS__)

// ─────────────────────────────────────────────────────────────────────────────
// GLSL shaders
// ─────────────────────────────────────────────────────────────────────────────

static const char kVertexShader[] = R"glsl(
  attribute vec3 a_Position;
  attribute vec2 a_TexCoord;
  uniform   mat4 u_MVP;
  varying   vec2 v_TexCoord;
  void main() {
    gl_Position = u_MVP * vec4(a_Position, 1.0);
    v_TexCoord  = a_TexCoord;
  }
)glsl";

static const char kFragmentShader[] = R"glsl(
  precision mediump float;
  uniform sampler2D u_Texture;
  varying vec2      v_TexCoord;
  void main() {
    gl_FragColor = texture2D(u_Texture, v_TexCoord);
  }
)glsl";

// ─────────────────────────────────────────────────────────────────────────────
// Math helpers
// ─────────────────────────────────────────────────────────────────────────────

static constexpr float kPi  = 3.14159265358979323846f;
static constexpr float kFov = 65.0f * kPi / 180.0f;  // 65° like tvOS plugin

// Column-major 4×4 float matrix (OpenGL convention)
struct Mat4 {
  float m[16] = {0};
  static Mat4 Identity() {
    Mat4 r;
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
  }
};

static Mat4 MatMul(const Mat4 &a, const Mat4 &b) {
  Mat4 r;
  for (int col = 0; col < 4; col++)
    for (int row = 0; row < 4; row++)
      for (int k = 0; k < 4; k++)
        r.m[col * 4 + row] += a.m[k * 4 + row] * b.m[col * 4 + k];
  return r;
}

static Mat4 MakeRotY(float rad) {
  Mat4 r = Mat4::Identity();
  float c = cosf(rad), s = sinf(rad);
  r.m[0]  =  c;  r.m[8]  = s;
  r.m[2]  = -s;  r.m[10] = c;
  return r;
}

static Mat4 MakeRotX(float rad) {
  Mat4 r = Mat4::Identity();
  float c = cosf(rad), s = sinf(rad);
  r.m[5]  =  c;  r.m[9]  = -s;
  r.m[6]  =  s;  r.m[13] = c;
  return r;
}

static Mat4 MakePerspective(float fov_y, float aspect, float near_z,
                            float far_z) {
  Mat4 r;
  float f = 1.0f / tanf(fov_y / 2.0f);
  r.m[0]  = f / aspect;
  r.m[5]  = f;
  r.m[10] = (far_z + near_z) / (near_z - far_z);
  r.m[11] = -1.0f;
  r.m[14] = (2.0f * far_z * near_z) / (near_z - far_z);
  return r;
}

// ─────────────────────────────────────────────────────────────────────────────
// Shader helpers
// ─────────────────────────────────────────────────────────────────────────────

static GLuint CompileShader(GLenum type, const char *src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    LOGE("Shader compile error: %s", log);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

static GLuint LinkProgram(GLuint vert, GLuint frag) {
  GLuint p = glCreateProgram();
  glAttachShader(p, vert);
  glAttachShader(p, frag);
  glLinkProgram(p);
  GLint ok;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetProgramInfoLog(p, sizeof(log), nullptr, log);
    LOGE("Program link error: %s", log);
    glDeleteProgram(p);
    return 0;
  }
  return p;
}

// ─────────────────────────────────────────────────────────────────────────────
// GlSphereRenderer
// ─────────────────────────────────────────────────────────────────────────────

GlSphereRenderer::GlSphereRenderer() = default;
GlSphereRenderer::~GlSphereRenderer() { Destroy(); }

bool GlSphereRenderer::Init(int vpw, int vph) {
  viewport_width_  = vpw;
  viewport_height_ = vph;

  if (!BuildShaders()) return false;
  BuildMesh(/*lat_bands=*/64, /*lon_bands=*/64);
  LOGI("GlSphereRenderer initialised (%dx%d)", vpw, vph);
  return true;
}

void GlSphereRenderer::Resize(int w, int h) {
  viewport_width_  = w;
  viewport_height_ = h;
  glViewport(0, 0, w, h);
}

bool GlSphereRenderer::BuildShaders() {
  GLuint vert = CompileShader(GL_VERTEX_SHADER,   kVertexShader);
  GLuint frag = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
  if (!vert || !frag) return false;

  program_ = LinkProgram(vert, frag);
  glDeleteShader(vert);
  glDeleteShader(frag);
  if (!program_) return false;

  attr_position_ = glGetAttribLocation( program_, "a_Position");
  attr_texcoord_ = glGetAttribLocation( program_, "a_TexCoord");
  uni_mvp_       = glGetUniformLocation(program_, "u_MVP");
  uni_texture_   = glGetUniformLocation(program_, "u_Texture");
  return true;
}

void GlSphereRenderer::BuildMesh(int lat_bands, int lon_bands) {
  // Interleaved vertex data: [x, y, z, u, v]
  // We invert the sphere (x scale = -1, matches tvOS sphereNode.scale x:-1)
  std::vector<float> vertices;
  std::vector<uint16_t> indices;

  vertices.reserve(static_cast<size_t>((lat_bands + 1) * (lon_bands + 1) * 5));
  indices.reserve( static_cast<size_t>(lat_bands * lon_bands * 6));

  const float radius = 1.0f;  // Unit sphere; MVP scales into clip space

  for (int lat = 0; lat <= lat_bands; lat++) {
    float theta  = static_cast<float>(lat) / lat_bands * kPi;
    float sinT   = sinf(theta);
    float cosT   = cosf(theta);

    for (int lon = 0; lon <= lon_bands; lon++) {
      float phi  = static_cast<float>(lon) / lon_bands * 2.0f * kPi;
      float sinP = sinf(phi);
      float cosP = cosf(phi);

      // Position — flipped X so we view from inside
      float x = -radius * sinT * cosP;
      float y =  radius * cosT;
      float z =  radius * sinT * sinP;

      // UV — equirectangular: u increases left→right, v top→bottom
      float u = 1.0f - static_cast<float>(lon) / lon_bands;
      float v = 1.0f - static_cast<float>(lat) / lat_bands;

      vertices.push_back(x);
      vertices.push_back(y);
      vertices.push_back(z);
      vertices.push_back(u);
      vertices.push_back(v);
    }
  }

  for (int lat = 0; lat < lat_bands; lat++) {
    for (int lon = 0; lon < lon_bands; lon++) {
      uint16_t a = static_cast<uint16_t>(lat * (lon_bands + 1) + lon);
      uint16_t b = static_cast<uint16_t>(a + lon_bands + 1);
      indices.push_back(a);
      indices.push_back(b);
      indices.push_back(a + 1);
      indices.push_back(b);
      indices.push_back(b + 1);
      indices.push_back(a + 1);
    }
  }

  index_count_ = static_cast<GLuint>(indices.size());

  glGenBuffers(1, &vbo_vertices_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_vertices_);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
               vertices.data(), GL_STATIC_DRAW);

  glGenBuffers(1, &vbo_indices_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vbo_indices_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(indices.size() * sizeof(uint16_t)),
               indices.data(), GL_STATIC_DRAW);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void GlSphereRenderer::DrawFrame(GLuint texture_id, float yaw_rad,
                                 float pitch_rad) {
  glViewport(0, 0, viewport_width_, viewport_height_);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  glUseProgram(program_);

  // ── Build MVP ───────────────────────────────────────────────────────────────
  float aspect = viewport_width_ > 0
      ? static_cast<float>(viewport_width_) / static_cast<float>(viewport_height_)
      : 1.0f;
  Mat4 proj = MakePerspective(kFov, aspect, 0.1f, 200.0f);
  Mat4 rotY = MakeRotY(yaw_rad);
  Mat4 rotX = MakeRotX(pitch_rad);
  Mat4 view = MatMul(rotX, rotY);
  Mat4 mvp  = MatMul(proj, view);

  glUniformMatrix4fv(uni_mvp_, 1, GL_FALSE, mvp.m);

  // ── Bind video texture ──────────────────────────────────────────────────────
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture_id);
  glUniform1i(uni_texture_, 0);

  // ── Draw sphere ─────────────────────────────────────────────────────────────
  glBindBuffer(GL_ARRAY_BUFFER, vbo_vertices_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vbo_indices_);

  const GLsizei stride = 5 * sizeof(float);
  glEnableVertexAttribArray(attr_position_);
  glVertexAttribPointer(attr_position_, 3, GL_FLOAT, GL_FALSE, stride,
                        reinterpret_cast<void *>(0));

  glEnableVertexAttribArray(attr_texcoord_);
  glVertexAttribPointer(attr_texcoord_, 2, GL_FLOAT, GL_FALSE, stride,
                        reinterpret_cast<void *>(3 * sizeof(float)));

  glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(index_count_),
                 GL_UNSIGNED_SHORT, nullptr);

  glDisableVertexAttribArray(attr_position_);
  glDisableVertexAttribArray(attr_texcoord_);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void GlSphereRenderer::Destroy() {
  if (program_)      { glDeleteProgram(program_);      program_ = 0; }
  if (vbo_vertices_) { glDeleteBuffers(1, &vbo_vertices_); vbo_vertices_ = 0; }
  if (vbo_indices_)  { glDeleteBuffers(1, &vbo_indices_);  vbo_indices_  = 0; }
}
