#include "tizen_360_video_player_plugin.h"

#include <flutter/method_channel.h>
#include <flutter/plugin_registrar.h>
#include <flutter/standard_method_codec.h>

#include <memory>
#include <string>

#include "tizen_360_view.h"

// ─────────────────────────────────────────────────────────────────────────────
// PlatformViewFactory — creates one Tizen360View per platform view instance
// ─────────────────────────────────────────────────────────────────────────────

class Tizen360VideoPlayerFactory : public flutter::PlatformViewFactory {
 public:
  explicit Tizen360VideoPlayerFactory(flutter::BinaryMessenger *messenger)
      : messenger_(messenger) {}

  flutter::PlatformView *Create(int64_t view_id, double width, double height,
                                const flutter::EncodableValue &args) override {
    return new Tizen360View(messenger_, view_id, width, height, args);
  }

 private:
  flutter::BinaryMessenger *messenger_;
};

// ─────────────────────────────────────────────────────────────────────────────
// Plugin registration
// ─────────────────────────────────────────────────────────────────────────────

// static
void Tizen360VideoPlayerPlugin::RegisterWithRegistrar(
    flutter::PluginRegistrar *registrar) {
  // Plugin-level channel (returns platform version for diagnostics)
  auto channel =
      std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
          registrar->messenger(), "tizen_360_video_player",
          &flutter::StandardMethodCodec::GetInstance());

  auto plugin = std::make_unique<Tizen360VideoPlayerPlugin>();
  channel->SetMethodCallHandler(
      [plugin_ptr = plugin.get()](const auto &call, auto result) {
        plugin_ptr->HandleMethodCall(call, std::move(result));
      });

  // Register the platform view factory under the viewType key used in Dart
  registrar->RegisterViewFactory(
      "tizen_360_video_player_view",
      std::make_unique<Tizen360VideoPlayerFactory>(registrar->messenger()));

  registrar->AddPlugin(std::move(plugin));
}

Tizen360VideoPlayerPlugin::Tizen360VideoPlayerPlugin() = default;
Tizen360VideoPlayerPlugin::~Tizen360VideoPlayerPlugin() = default;

void Tizen360VideoPlayerPlugin::HandleMethodCall(
    const flutter::MethodCall<flutter::EncodableValue> &method_call,
    std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {
  if (method_call.method_name() == "getPlatformVersion") {
    result->Success(flutter::EncodableValue(std::string("Tizen 6.0+")));
  } else {
    result->NotImplemented();
  }
}
