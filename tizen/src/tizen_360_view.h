#ifndef TIZEN_360_VIEW_H_
#define TIZEN_360_VIEW_H_

#include <flutter/encodable_value.h>
#include <flutter/method_channel.h>
#include <flutter/platform_view.h>
#include <flutter/standard_method_codec.h>

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <Ecore.h>
#include <Ecore_Evas.h>
#include <player.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "gl_sphere_renderer.h"

// ─────────────────────────────────────────────────────────────────────────────
// Tizen360View
//
// Implements flutter::PlatformView.
//
// Responsibilities:
//   1. Own an Evas_Object (GL surface) embedded inside the Flutter window.
//   2. Decode video with Tizen capi-media-player; upload each decoded frame to
//      a GL texture via the TBM/Evas callback path.
//   3. Render the video texture onto a 3D sphere with GlSphereRenderer every
//      frame using Evas GL.
//   4. Handle TV remote D-pad key events to pan the camera (yaw/pitch).
//   5. Bridge Dart method-channel calls (loadUrl, play, pause, seekTo, pan)
//      and send back callbacks (onReady, onPlaybackStateChanged,
//      onPositionChanged, onError).
// ─────────────────────────────────────────────────────────────────────────────
class Tizen360View : public flutter::PlatformView {
 public:
  Tizen360View(flutter::BinaryMessenger *messenger, int64_t view_id,
               double width, double height,
               const flutter::EncodableValue &args);
  ~Tizen360View() override;

  // flutter::PlatformView overrides
  Evas_Object *GetNativeHandle() override;

  // Key event handler — called by the host app when D-pad events arrive.
  // Keys: "Up", "Down", "Left", "Right"
  void OnKeyDown(const std::string &key_name);

 private:
  // ── Setup ──
  void InitEvasGl();
  void InitPlayer();

  // ── Render loop ──
  static void OnDrawCallback(void *data, Evas_Object *obj);
  void DrawFrame();

  // ── Player callbacks ──
  static void OnPlayerPrepared(void *user_data);
  static void OnPlayerCompleted(void *user_data);
  static void OnPlayerError(int error_code, void *user_data);
  static void OnMediaPacketVideoDecoded(media_packet_h pkt, void *user_data);

  // ── Method channel handler ──
  void HandleMethodCall(
      const flutter::MethodCall<flutter::EncodableValue> &call,
      std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result);

  // ── Camera helpers ──
  void ApplyPan(float dx, float dy);

  // ── Position timer ──
  static Eina_Bool OnPositionTimer(void *user_data);

  // ── Members ──────────────────────────────────────────────────────────────

  // Flutter
  int64_t view_id_;
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>> channel_;

  // Evas / EGL
  Ecore_Evas   *ecore_evas_  = nullptr;
  Evas_Object  *evas_obj_    = nullptr;
  Evas_GL      *evas_gl_     = nullptr;
  Evas_GL_Context *gl_ctx_   = nullptr;
  Evas_GL_Surface *gl_surf_  = nullptr;
  Evas_GL_API     *gl_api_   = nullptr;

  // Renderer
  GlSphereRenderer renderer_;

  // Video texture
  GLuint video_texture_id_ = 0;
  std::atomic<bool> new_frame_available_{false};
  // Raw RGBA buffer for the latest decoded frame
  std::vector<uint8_t> frame_buffer_;
  int frame_width_  = 1920;
  int frame_height_ = 1080;
  std::mutex frame_mutex_;

  // capi-media-player
  player_h player_ = nullptr;
  std::atomic<bool> player_ready_{false};

  // Camera angles (radians)
  float yaw_   = 0.0f;  // horizontal — starts looking forward
  float pitch_ = 0.0f;  // vertical

  // Position reporting timer
  Ecore_Timer *pos_timer_ = nullptr;

  // Viewport
  int width_;
  int height_;

  // D-pad sensitivity (radians per key event)
  static constexpr float kPanStep = 0.05f;
  // Pitch clamp
  static constexpr float kMaxPitch = 1.5533f;  // ~89°
};

#endif  // TIZEN_360_VIEW_H_
