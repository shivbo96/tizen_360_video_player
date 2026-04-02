import 'dart:async';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';

/// Controller for a [Tizen360VideoPlayerView].
///
/// Obtain a reference via the [Tizen360VideoPlayerView.onViewReady] callback
/// after the native platform view has been created.
class Tizen360VideoPlayerController {
  final MethodChannel _channel;

  // ── State notifiers ──────────────────────────────────────────────────────────

  /// `true` when the player has buffered enough data and is ready to play.
  final ValueNotifier<bool> isReadyNotifier = ValueNotifier<bool>(false);

  /// `true` while the video is actively playing.
  final ValueNotifier<bool> isPlayingNotifier = ValueNotifier<bool>(false);

  /// Non-null when a playback error has occurred.
  final ValueNotifier<String?> errorNotifier = ValueNotifier<String?>(null);

  /// Current playback position, in whole seconds.
  final ValueNotifier<int> positionNotifier = ValueNotifier<int>(0);

  /// Total video duration, in whole seconds. `0` until the player is ready.
  final ValueNotifier<int> durationNotifier = ValueNotifier<int>(0);

  Tizen360VideoPlayerController(int id)
      : _channel = MethodChannel('tizen_360_video_player_view_$id') {
    _channel.setMethodCallHandler(_handleMethodCall);
  }

  // ── Incoming calls from native ───────────────────────────────────────────────

  Future<void> _handleMethodCall(MethodCall call) async {
    switch (call.method) {
      case 'onReady':
        isReadyNotifier.value = true;
        break;
      case 'onError':
        errorNotifier.value = call.arguments['error']?.toString();
        break;
      case 'onPlaybackStateChanged':
        isPlayingNotifier.value =
            call.arguments['isPlaying'] as bool? ?? false;
        break;
      case 'onPositionChanged':
        final double pos = (call.arguments['position'] as num?)?.toDouble() ?? 0.0;
        final double dur = (call.arguments['duration'] as num?)?.toDouble() ?? 0.0;
        positionNotifier.value = pos.toInt();
        if (dur > 0 && durationNotifier.value != dur.toInt()) {
          durationNotifier.value = dur.toInt();
        }
        break;
      default:
        break;
    }
  }

  // ── Outgoing calls to native ─────────────────────────────────────────────────

  /// Load a 360° video from [url].
  /// Supported schemes: HTTP/HTTPS (MP4, HLS, DASH).
  Future<void> loadUrl(String url) async {
    await _channel.invokeMethod('loadUrl', {'url': url});
  }

  /// Start or resume playback.
  Future<void> play() async {
    await _channel.invokeMethod('play');
  }

  /// Pause playback.
  Future<void> pause() async {
    await _channel.invokeMethod('pause');
  }

  /// Seek to a position in the video.
  Future<void> seekTo(Duration position) async {
    await _channel.invokeMethod(
        'seekTo', {'timeInSeconds': position.inSeconds.toDouble()});
  }

  /// Programmatically pan the 360° camera.
  ///
  /// [dx] is the horizontal delta (positive = pan right),
  /// [dy] is the vertical delta (positive = tilt up).
  /// Values are in radians and typically small (e.g. 0.03 per key press).
  ///
  /// The native layer also handles D-pad arrow keys directly, so this is
  /// mainly useful for custom on-screen controls or animation.
  Future<void> panCamera({required double dx, required double dy}) async {
    await _channel.invokeMethod('pan', {'dx': dx, 'dy': dy});
  }

  /// Release all listeners. Call this when the owning widget is disposed.
  void dispose() {
    isReadyNotifier.dispose();
    isPlayingNotifier.dispose();
    errorNotifier.dispose();
    positionNotifier.dispose();
    durationNotifier.dispose();
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Widget
// ─────────────────────────────────────────────────────────────────────────────

/// A full-screen 360° / panoramic video player platform view for Tizen OS.
///
/// Wrap this in a [SizedBox] or [Expanded] to constrain its size.
/// The [onViewReady] callback fires once the native view is initialised and
/// provides a [Tizen360VideoPlayerController] for playback control.
///
/// Example:
/// ```dart
/// Tizen360VideoPlayerView(
///   onViewReady: (ctrl) async {
///     await ctrl.loadUrl('https://example.com/360.mp4');
///     await ctrl.play();
///   },
/// )
/// ```
class Tizen360VideoPlayerView extends StatelessWidget {
  /// Called once the native platform view is ready.
  final Function(Tizen360VideoPlayerController) onViewReady;

  const Tizen360VideoPlayerView({
    super.key,
    required this.onViewReady,
  });

  @override
  Widget build(BuildContext context) {
    // flutter-tizen reports as TargetPlatform.android at the Dart layer,
    // because it reuses Flutter's Android engine embedding entry-points.
    // We guard against non-Tizen/Android desktop & iOS builds.
    if (defaultTargetPlatform != TargetPlatform.android) {
      return Container(
        color: const Color(0xFF000000),
        child: const Center(
          child: Text(
            'Tizen 360 Video Player is not supported on this platform.',
            style: TextStyle(color: Color(0xFFFFFFFF)),
            textAlign: TextAlign.center,
          ),
        ),
      );
    }

    return SizedBox.expand(
      child: AndroidView(
        viewType: 'tizen_360_video_player_view',
        onPlatformViewCreated: (int id) {
          onViewReady(Tizen360VideoPlayerController(id));
        },
        creationParamsCodec: const StandardMessageCodec(),
      ),
    );
  }
}
