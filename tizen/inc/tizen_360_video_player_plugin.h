#ifndef TIZEN_360_VIDEO_PLAYER_PLUGIN_H_
#define TIZEN_360_VIDEO_PLAYER_PLUGIN_H_

#include <flutter/plugin_registrar.h>

// Plugin entry point — called automatically by the flutter-tizen embedder.
// Registers the plugin-level method channel and the platform view factory
// that renders the 360° sphere.
class Tizen360VideoPlayerPlugin : public flutter::Plugin {
 public:
  static void RegisterWithRegistrar(flutter::PluginRegistrar *registrar);

  Tizen360VideoPlayerPlugin();
  ~Tizen360VideoPlayerPlugin() override;

  // Non-copyable.
  Tizen360VideoPlayerPlugin(const Tizen360VideoPlayerPlugin &) = delete;
  Tizen360VideoPlayerPlugin &operator=(const Tizen360VideoPlayerPlugin &) =
      delete;

 private:
  void HandleMethodCall(
      const flutter::MethodCall<flutter::EncodableValue> &method_call,
      std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result);
};

#endif  // TIZEN_360_VIDEO_PLAYER_PLUGIN_H_
