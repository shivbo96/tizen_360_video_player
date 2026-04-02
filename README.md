# tizen_360_video_player

A Flutter plugin for **360° / panoramic video playback** on **Tizen OS** (Samsung Smart TVs).

Built to mirror the `tvos_360_video_player` plugin architecture, sharing the same Dart method-channel API while using a fully native C++ Tizen implementation.

---

## Features

- Equirectangular 360° video rendered on a 3D sphere with **OpenGL ES 2.0**
- Hardware-accelerated video decoding via **Tizen capi-media-player** (`player_h`)
- D-pad remote control panning (arrow keys on Samsung TV remote)
- Programmatic camera panning via Dart (`panCamera`)
- Playback controls: `loadUrl`, `play`, `pause`, `seekTo`
- Callbacks: `onReady`, `onPlaybackStateChanged`, `onPositionChanged`, `onError`

---

## Requirements

| Requirement   | Version                       |
|---------------|-------------------------------|
| flutter-tizen | ≥ 2.10.0                      |
| Tizen SDK     | ≥ 6.0                         |
| Target device | Samsung Smart TV (Tizen 6.0+) |
| OpenGL ES     | 2.0                           |

---

## Usage

```dart
import 'package:tizen_360_video_player/tizen_360_video_player.dart';

// In your widget tree:
Tizen360VideoPlayerView(
  onViewReady: (controller) {
    controller.loadUrl('https://example.com/360_video.mp4');
    controller.play();
  },
)
```

### Controller API

```dart
final controller = Tizen360VideoPlayerController(id);

// Load a 360 video URL (HTTP/HLS/DASH supported)
await controller.loadUrl('https://…');

// Playback
await controller.play();
await controller.pause();
await controller.seekTo(Duration(seconds: 30));

// Camera panning (also handled automatically via TV remote D-pad)
await controller.panCamera(dx: 0.05, dy: 0.0);

// Listen to state changes
controller.isReadyNotifier.addListener(() { … });
controller.isPlayingNotifier.addListener(() { … });
controller.positionNotifier.addListener(() { … });
controller.durationNotifier.addListener(() { … });
controller.errorNotifier.addListener(() { … });
```

---

## Setup

### 1. Add the plugin to your `pubspec.yaml`

```yaml
dependencies:
  tizen_360_video_player:
    path: ../plugins/tizen_360_video_player
```

### 2. Add privileges in `tizen/tizen-manifest.xml`

```xml
<privileges>
  <privilege>http://tizen.org/privilege/internet</privilege>
  <privilege>http://tizen.org/privilege/mediastorage</privilege>
  <privilege>http://tizen.org/privilege/externalstorage</privilege>
  <privilege>http://tizen.org/privilege/display</privilege>
</privileges>
```

### 3. Build

```bash
flutter-tizen build tpk
```
