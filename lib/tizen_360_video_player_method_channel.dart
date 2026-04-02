import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

import 'tizen_360_video_player_platform_interface.dart';

/// An implementation of [Tizen360VideoPlayerPlatform] that uses method
/// channels for the plugin-level channel (not the per-view channel).
class MethodChannelTizen360VideoPlayer extends Tizen360VideoPlayerPlatform {
  @visibleForTesting
  final methodChannel = const MethodChannel('tizen_360_video_player');

  @override
  Future<String?> getPlatformVersion() async {
    final version =
        await methodChannel.invokeMethod<String>('getPlatformVersion');
    return version;
  }
}
