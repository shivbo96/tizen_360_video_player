import 'package:plugin_platform_interface/plugin_platform_interface.dart';

import 'tizen_360_video_player_method_channel.dart';

/// The interface that implementations of `tizen_360_video_player` must
/// implement.
///
/// Platform implementations should extend this class rather than implement it,
/// because `implements` does not consider newly added methods to be breaking
/// changes. Extending this class (using `extends`) ensures that the subclass
/// will get the default implementation, while `MockPlatform` for tests can
/// still use `implements`.
abstract class Tizen360VideoPlayerPlatform extends PlatformInterface {
  Tizen360VideoPlayerPlatform() : super(token: _token);

  static final Object _token = Object();

  static Tizen360VideoPlayerPlatform _instance =
      MethodChannelTizen360VideoPlayer();

  /// The default instance of [Tizen360VideoPlayerPlatform] to use.
  static Tizen360VideoPlayerPlatform get instance => _instance;

  static set instance(Tizen360VideoPlayerPlatform instance) {
    PlatformInterface.verifyToken(instance, _token);
    _instance = instance;
  }

  /// Returns the platform version string (for debugging).
  Future<String?> getPlatformVersion() {
    throw UnimplementedError('getPlatformVersion() has not been implemented.');
  }
}
