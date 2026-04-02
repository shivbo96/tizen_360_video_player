#include "tizen_360_view.h"

#include <dlog.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#define LOG_TAG "Tizen360View"
#define LOGI(...) dlog_print(DLOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) dlog_print(DLOG_ERROR, LOG_TAG, __VA_ARGS__)

// ─────────────────────────────────────────────────────────────────────────────
// Constructor / Destructor
// ─────────────────────────────────────────────────────────────────────────────

Tizen360View::Tizen360View(flutter::BinaryMessenger *messenger,
                           int64_t view_id, double width, double height,
                           const flutter::EncodableValue & /*args*/)
    : view_id_(view_id),
      width_(static_cast<int>(width)),
      height_(static_cast<int>(height)) {

  // ── Method channel ──────────────────────────────────────────────────────────
  std::string channel_name =
      "tizen_360_video_player_view_" + std::to_string(view_id_);
  channel_ = std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
      messenger, channel_name, &flutter::StandardMethodCodec::GetInstance());
  channel_->SetMethodCallHandler([this](const auto &call, auto result) {
    HandleMethodCall(call, std::move(result));
  });

  // ── Evas GL surface ─────────────────────────────────────────────────────────
  InitEvasGl();

  // ── Position reporting timer (fires every 500 ms) ───────────────────────────
  pos_timer_ = ecore_timer_add(0.5, OnPositionTimer, this);
}

Tizen360View::~Tizen360View() {
  if (pos_timer_) { ecore_timer_del(pos_timer_); pos_timer_ = nullptr; }

  // Destroy player
  if (player_) {
    player_state_e st;
    player_get_state(player_, &st);
    if (st == PLAYER_STATE_PLAYING || st == PLAYER_STATE_PAUSED)
      player_stop(player_);
    if (st != PLAYER_STATE_IDLE)
      player_unprepare(player_);
    player_destroy(player_);
    player_ = nullptr;
  }

  // Destroy GL resources (must be called with context current)
  if (evas_gl_ && gl_ctx_ && gl_surf_) {
    evas_gl_make_current(evas_gl_, gl_surf_, gl_ctx_);
    if (video_texture_id_) glDeleteTextures(1, &video_texture_id_);
    renderer_.Destroy();
    evas_gl_surface_destroy(evas_gl_, gl_surf_);
    evas_gl_context_destroy(evas_gl_, gl_ctx_);
    evas_gl_free(evas_gl_);
  }

  if (evas_obj_) evas_object_del(evas_obj_);
  if (ecore_evas_) ecore_evas_free(ecore_evas_);
}

// ─────────────────────────────────────────────────────────────────────────────
// PlatformView — return the native Evas_Object handle to Flutter embedder
// ─────────────────────────────────────────────────────────────────────────────

Evas_Object *Tizen360View::GetNativeHandle() {
  return evas_obj_;
}

// ─────────────────────────────────────────────────────────────────────────────
// Evas GL Initialisation
// ─────────────────────────────────────────────────────────────────────────────

void Tizen360View::InitEvasGl() {
  ecore_evas_init();

  // Create an Ecore_Evas to host the GL canvas.
  // In the flutter-tizen embedder, the parent window is the Flutter window;
  // we retrieve it via ecore_evas_ecore_evas_get, but for the plugin we
  // create our own offscreen Ecore_Evas and hand the Evas_Object to Flutter.
  ecore_evas_ = ecore_evas_gl_x11_new(nullptr, 0, 0, 0, width_, height_);
  if (!ecore_evas_) {
    LOGE("Failed to create Ecore_Evas");
    return;
  }

  Evas *evas = ecore_evas_get(ecore_evas_);

  // Create the GL image object
  evas_obj_ = evas_object_image_add(evas);
  evas_object_image_size_set(evas_obj_, width_, height_);
  evas_object_resize(evas_obj_, width_, height_);
  evas_object_show(evas_obj_);

  // Initialise Evas GL
  Evas_GL_Config *cfg = evas_gl_config_new();
  cfg->color_format   = EVAS_GL_RGBA_8888;
  cfg->depth_bits     = EVAS_GL_DEPTH_BIT_24;
  cfg->stencil_bits   = EVAS_GL_STENCIL_NONE;
  cfg->options_bits   = EVAS_GL_OPTIONS_NONE;

  evas_gl_ = evas_gl_new(evas);
  gl_ctx_  = evas_gl_context_create(evas_gl_, nullptr);
  gl_surf_ = evas_gl_surface_create(evas_gl_, cfg, width_, height_);
  gl_api_  = evas_gl_api_get(evas_gl_);

  evas_gl_config_free(cfg);

  if (!gl_ctx_ || !gl_surf_) {
    LOGE("Failed to create Evas GL context/surface");
    return;
  }

  // Make current and initialise the sphere renderer
  evas_gl_make_current(evas_gl_, gl_surf_, gl_ctx_);
  renderer_.Init(width_, height_);

  // Create the video texture (initially black)
  glGenTextures(1, &video_texture_id_);
  glBindTexture(GL_TEXTURE_2D, video_texture_id_);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  // Allocate placeholder (black)
  std::vector<uint8_t> black(static_cast<size_t>(frame_width_ * frame_height_ * 4), 0);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frame_width_, frame_height_,
               0, GL_RGBA, GL_UNSIGNED_BYTE, black.data());
  glBindTexture(GL_TEXTURE_2D, 0);

  // Register the draw callback so every Evas render triggers our GL draw
  evas_object_image_pixels_get_callback_set(evas_obj_, OnDrawCallback, this);

  LOGI("Evas GL initialised (%dx%d)", width_, height_);
}

// ─────────────────────────────────────────────────────────────────────────────
// Render loop
// ─────────────────────────────────────────────────────────────────────────────

// static
void Tizen360View::OnDrawCallback(void *data, Evas_Object * /*obj*/) {
  reinterpret_cast<Tizen360View *>(data)->DrawFrame();
}

void Tizen360View::DrawFrame() {
  if (!evas_gl_ || !gl_ctx_ || !gl_surf_) return;
  evas_gl_make_current(evas_gl_, gl_surf_, gl_ctx_);

  // Upload a new video frame if one arrived from the decoder thread
  if (new_frame_available_.exchange(false)) {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    if (!frame_buffer_.empty()) {
      glBindTexture(GL_TEXTURE_2D, video_texture_id_);
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frame_width_, frame_height_,
                      GL_RGBA, GL_UNSIGNED_BYTE, frame_buffer_.data());
      glBindTexture(GL_TEXTURE_2D, 0);
    }
  }

  renderer_.DrawFrame(video_texture_id_, yaw_, pitch_);

  // Flush Evas GL surface into the Evas image object
  Evas_GL_API *api = gl_api_;
  if (api && api->evasglSwapBuffers)
    api->evasglSwapBuffers(evas_gl_, gl_surf_);

  // Request next frame
  evas_object_image_pixels_dirty_set(evas_obj_, EINA_TRUE);
}

// ─────────────────────────────────────────────────────────────────────────────
// Player
// ─────────────────────────────────────────────────────────────────────────────

void Tizen360View::InitPlayer() {
  if (player_) {
    player_state_e st;
    player_get_state(player_, &st);
    if (st == PLAYER_STATE_PLAYING || st == PLAYER_STATE_PAUSED)
      player_stop(player_);
    if (st != PLAYER_STATE_IDLE)
      player_unprepare(player_);
    player_destroy(player_);
    player_ = nullptr;
  }
  player_ready_.store(false);

  int ret = player_create(&player_);
  if (ret != PLAYER_ERROR_NONE) {
    LOGE("player_create failed: %d", ret);
    return;
  }

  // Decoded frames are delivered as media_packet_h (RGBA/YUV).
  // We register a video frame callback so we can upload to our GL texture.
  player_set_media_packet_video_frame_decoded_cb(player_,
                                                 OnMediaPacketVideoDecoded,
                                                 this);
  player_set_completed_cb(player_, OnPlayerCompleted, this);
  player_set_error_cb(player_,     OnPlayerError,     this);
}

// static
void Tizen360View::OnPlayerPrepared(void *user_data) {
  auto *self = reinterpret_cast<Tizen360View *>(user_data);
  self->player_ready_.store(true);
  LOGI("Player prepared — ready to play");
  // Notify Dart
  self->channel_->InvokeMethod("onReady", nullptr);
}

// static
void Tizen360View::OnPlayerCompleted(void *user_data) {
  auto *self = reinterpret_cast<Tizen360View *>(user_data);
  self->channel_->InvokeMethod(
      "onPlaybackStateChanged",
      std::make_unique<flutter::EncodableValue>(
          flutter::EncodableMap{{flutter::EncodableValue("isPlaying"),
                                 flutter::EncodableValue(false)}}));
}

// static
void Tizen360View::OnPlayerError(int error_code, void *user_data) {
  auto *self = reinterpret_cast<Tizen360View *>(user_data);
  std::string msg = "Player error code: " + std::to_string(error_code);
  LOGE("%s", msg.c_str());
  self->channel_->InvokeMethod(
      "onError",
      std::make_unique<flutter::EncodableValue>(
          flutter::EncodableMap{{flutter::EncodableValue("error"),
                                 flutter::EncodableValue(msg)}}));
}

// static — called on a decoder thread; do NOT call GL here.
void Tizen360View::OnMediaPacketVideoDecoded(media_packet_h pkt,
                                             void *user_data) {
  auto *self = reinterpret_cast<Tizen360View *>(user_data);

  // Extract raw RGBA data from the media packet
  tbm_surface_h surface = nullptr;
  if (media_packet_get_tbm_surface(pkt, &surface) != MEDIA_PACKET_ERROR_NONE ||
      !surface) {
    media_packet_destroy(pkt);
    return;
  }

  tbm_surface_info_s info;
  if (tbm_surface_get_info(surface, &info) != TBM_SURFACE_ERROR_NONE) {
    media_packet_destroy(pkt);
    return;
  }

  // Map the surface planes into a contiguous RGBA buffer
  {
    std::lock_guard<std::mutex> lock(self->frame_mutex_);

    // Update frame dimensions (may change e.g. from IDLE to first frame)
    if (self->frame_width_  != static_cast<int>(info.width) ||
        self->frame_height_ != static_cast<int>(info.height)) {
      self->frame_width_  = static_cast<int>(info.width);
      self->frame_height_ = static_cast<int>(info.height);
    }

    size_t total = static_cast<size_t>(info.width * info.height * 4);
    self->frame_buffer_.resize(total);

    // TBM surfaces from the media player are typically in NV12 (YUV 4:2:0).
    // For simplicity we handle a single-plane RGBA case here. Production code
    // should convert YUV→RGBA using libyuv or a custom GLSL shader.
    if (info.num_planes == 1 && info.planes[0].size >= total) {
      std::memcpy(self->frame_buffer_.data(), info.planes[0].ptr, total);
    }
    // TODO: Add YUV → RGBA conversion for NV12/I420 surfaces.
  }

  self->new_frame_available_.store(true);
  // Request re-render
  evas_object_image_pixels_dirty_set(self->evas_obj_, EINA_TRUE);

  media_packet_destroy(pkt);
}

// ─────────────────────────────────────────────────────────────────────────────
// Position timer
// ─────────────────────────────────────────────────────────────────────────────

// static
Eina_Bool Tizen360View::OnPositionTimer(void *user_data) {
  auto *self = reinterpret_cast<Tizen360View *>(user_data);
  if (!self->player_ || !self->player_ready_.load()) return EINA_TRUE;

  int pos_ms = 0;
  player_get_play_position(self->player_, &pos_ms);

  player_state_e st;
  player_get_state(self->player_, &st);
  if (st != PLAYER_STATE_PLAYING && st != PLAYER_STATE_PAUSED)
    return EINA_TRUE;

  // Duration
  int dur_ms = 0;
  player_get_duration(self->player_, &dur_ms);

  double pos_s = pos_ms / 1000.0;
  double dur_s = dur_ms / 1000.0;

  self->channel_->InvokeMethod(
      "onPositionChanged",
      std::make_unique<flutter::EncodableValue>(flutter::EncodableMap{
          {flutter::EncodableValue("position"), flutter::EncodableValue(pos_s)},
          {flutter::EncodableValue("duration"), flutter::EncodableValue(dur_s)},
      }));

  return EINA_TRUE;  // Keep the timer running
}

// ─────────────────────────────────────────────────────────────────────────────
// Method channel handler
// ─────────────────────────────────────────────────────────────────────────────

void Tizen360View::HandleMethodCall(
    const flutter::MethodCall<flutter::EncodableValue> &call,
    std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {

  const std::string &method = call.method_name();

  if (method == "loadUrl") {
    const auto *args = std::get_if<flutter::EncodableMap>(call.arguments());
    if (!args) { result->Error("BAD_ARGS", "Expected map"); return; }

    auto it = args->find(flutter::EncodableValue("url"));
    if (it == args->end()) { result->Error("BAD_ARGS", "Missing url"); return; }

    std::string url = std::get<std::string>(it->second);
    LOGI("loadUrl: %s", url.c_str());

    InitPlayer();
    player_set_uri(player_, url.c_str());

    // Async prepare — OnPlayerPrepared fires when buffering is complete.
    int ret = player_prepare_async(player_, OnPlayerPrepared, this);
    if (ret != PLAYER_ERROR_NONE) {
      result->Error("PLAYER_ERROR", "player_prepare_async failed: " +
                    std::to_string(ret));
      return;
    }
    result->Success();

  } else if (method == "play") {
    if (!player_) { result->Error("NO_PLAYER", "Call loadUrl first"); return; }
    player_start(player_);
    channel_->InvokeMethod(
        "onPlaybackStateChanged",
        std::make_unique<flutter::EncodableValue>(flutter::EncodableMap{
            {flutter::EncodableValue("isPlaying"),
             flutter::EncodableValue(true)}}));
    result->Success();

  } else if (method == "pause") {
    if (!player_) { result->Error("NO_PLAYER", "Call loadUrl first"); return; }
    player_pause(player_);
    channel_->InvokeMethod(
        "onPlaybackStateChanged",
        std::make_unique<flutter::EncodableValue>(flutter::EncodableMap{
            {flutter::EncodableValue("isPlaying"),
             flutter::EncodableValue(false)}}));
    result->Success();

  } else if (method == "seekTo") {
    const auto *args = std::get_if<flutter::EncodableMap>(call.arguments());
    if (!args) { result->Error("BAD_ARGS", "Expected map"); return; }

    auto it = args->find(flutter::EncodableValue("timeInSeconds"));
    if (it == args->end()) {
      result->Error("BAD_ARGS", "Missing timeInSeconds");
      return;
    }
    double secs = std::get<double>(it->second);
    int ms = static_cast<int>(secs * 1000.0);

    // player_set_play_position is synchronous on Tizen; use async version
    player_set_play_position(player_, ms, /*accurate=*/true, nullptr, nullptr);
    result->Success();

  } else if (method == "pan") {
    const auto *args = std::get_if<flutter::EncodableMap>(call.arguments());
    if (!args) { result->Error("BAD_ARGS", "Expected map"); return; }

    double dx = 0, dy = 0;
    auto ix = args->find(flutter::EncodableValue("dx"));
    auto iy = args->find(flutter::EncodableValue("dy"));
    if (ix != args->end()) dx = std::get<double>(ix->second);
    if (iy != args->end()) dy = std::get<double>(iy->second);
    ApplyPan(static_cast<float>(dx), static_cast<float>(dy));
    result->Success();

  } else {
    result->NotImplemented();
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Camera
// ─────────────────────────────────────────────────────────────────────────────

void Tizen360View::ApplyPan(float dx, float dy) {
  yaw_   -= dx;
  pitch_ -= dy;
  pitch_  = std::clamp(pitch_, -kMaxPitch, kMaxPitch);
  // Request re-render on next Evas tick
  evas_object_image_pixels_dirty_set(evas_obj_, EINA_TRUE);
}

void Tizen360View::OnKeyDown(const std::string &key_name) {
  if      (key_name == "Left")  ApplyPan( kPanStep, 0.0f);
  else if (key_name == "Right") ApplyPan(-kPanStep, 0.0f);
  else if (key_name == "Up")    ApplyPan(0.0f,  kPanStep);
  else if (key_name == "Down")  ApplyPan(0.0f, -kPanStep);
}
