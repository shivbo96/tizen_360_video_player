import 'dart:async';
import 'package:flutter/material.dart';
import 'package:tizen_360_video_player/tizen_360_video_player.dart';

void main() {
  runApp(const MyApp());
}

class MyApp extends StatelessWidget {
  const MyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Tizen 360° Video Player',
      theme: ThemeData.dark().copyWith(
        colorScheme: const ColorScheme.dark(primary: Color(0xFF00B4FF)),
        scaffoldBackgroundColor: Colors.black,
      ),
      home: const PlayerScreen(),
      debugShowCheckedModeBanner: false,
    );
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Demo 360° video URLs (equirectangular MP4)
// ─────────────────────────────────────────────────────────────────────────────
const List<Map<String, String>> kDemoVideos = [
  {
    'title': 'Sample 360° — Big Buck Bunny (demo)',
    'url':
        'https://commondatastorage.googleapis.com/gtv-videos-bucket/sample/BigBuckBunny.mp4',
  },
  {
    'title': 'Sample 360° — Elephant Dream (demo)',
    'url':
        'https://commondatastorage.googleapis.com/gtv-videos-bucket/sample/ElephantsDream.mp4',
  },
];

// ─────────────────────────────────────────────────────────────────────────────
// Player screen
// ─────────────────────────────────────────────────────────────────────────────

class PlayerScreen extends StatefulWidget {
  const PlayerScreen({super.key});

  @override
  State<PlayerScreen> createState() => _PlayerScreenState();
}

class _PlayerScreenState extends State<PlayerScreen> {
  Tizen360VideoPlayerController? _controller;

  bool _isReady    = false;
  bool _isPlaying  = false;
  int  _position   = 0;
  int  _duration   = 0;
  String? _error;

  int _selectedVideo = 0;

  // ── Lifecycle ───────────────────────────────────────────────────────────────

  @override
  void dispose() {
    _controller?.dispose();
    super.dispose();
  }

  void _onViewReady(Tizen360VideoPlayerController controller) {
    _controller = controller;

    controller.isReadyNotifier.addListener(() {
      if (mounted) setState(() => _isReady = controller.isReadyNotifier.value);
    });
    controller.isPlayingNotifier.addListener(() {
      if (mounted) setState(() => _isPlaying = controller.isPlayingNotifier.value);
    });
    controller.positionNotifier.addListener(() {
      if (mounted) setState(() => _position = controller.positionNotifier.value);
    });
    controller.durationNotifier.addListener(() {
      if (mounted) setState(() => _duration = controller.durationNotifier.value);
    });
    controller.errorNotifier.addListener(() {
      if (mounted) setState(() => _error = controller.errorNotifier.value);
    });

    // Auto-load the first demo video
    _loadVideo(_selectedVideo);
  }

  Future<void> _loadVideo(int index) async {
    if (_controller == null) return;
    setState(() {
      _isReady   = false;
      _isPlaying = false;
      _position  = 0;
      _duration  = 0;
      _error     = null;
      _selectedVideo = index;
    });
    await _controller!.loadUrl(kDemoVideos[index]['url']!);
  }

  // ── Helpers ─────────────────────────────────────────────────────────────────

  String _formatTime(int seconds) {
    final m = seconds ~/ 60;
    final s = seconds % 60;
    return '${m.toString().padLeft(2, '0')}:${s.toString().padLeft(2, '0')}';
  }

  // ── Build ───────────────────────────────────────────────────────────────────

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: Column(
        children: [
          // ── Video area ────────────────────────────────────────────────────
          Expanded(
            child: Stack(
              children: [
                // 360 view
                Tizen360VideoPlayerView(onViewReady: _onViewReady),

                // Overlay: loading / error
                if (!_isReady && _error == null)
                  const Center(
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        CircularProgressIndicator(color: Color(0xFF00B4FF)),
                        SizedBox(height: 16),
                        Text('Loading 360° video…',
                            style: TextStyle(color: Colors.white70, fontSize: 18)),
                      ],
                    ),
                  ),

                if (_error != null)
                  Center(
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        const Icon(Icons.error_outline, color: Colors.redAccent, size: 64),
                        const SizedBox(height: 12),
                        Text('Error: $_error',
                            style: const TextStyle(color: Colors.redAccent, fontSize: 16),
                            textAlign: TextAlign.center),
                      ],
                    ),
                  ),

                // D-pad hint
                if (_isReady)
                  Positioned(
                    top: 16,
                    right: 16,
                    child: Container(
                      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
                      decoration: BoxDecoration(
                        color: Colors.black54,
                        borderRadius: BorderRadius.circular(8),
                      ),
                      child: const Text(
                        '← → ↑ ↓  to pan camera',
                        style: TextStyle(color: Colors.white70, fontSize: 14),
                      ),
                    ),
                  ),
              ],
            ),
          ),

          // ── Controls ──────────────────────────────────────────────────────
          _buildControls(),
        ],
      ),
    );
  }

  Widget _buildControls() {
    return Container(
      color: const Color(0xFF111111),
      padding: const EdgeInsets.all(16),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          // ── Video selector ──
          Row(
            children: List.generate(kDemoVideos.length, (i) {
              final selected = i == _selectedVideo;
              return Expanded(
                child: GestureDetector(
                  onTap: () => _loadVideo(i),
                  child: Container(
                    margin: const EdgeInsets.symmetric(horizontal: 4),
                    padding: const EdgeInsets.symmetric(vertical: 10, horizontal: 8),
                    decoration: BoxDecoration(
                      color: selected ? const Color(0xFF00B4FF) : const Color(0xFF222222),
                      borderRadius: BorderRadius.circular(8),
                    ),
                    child: Text(
                      kDemoVideos[i]['title']!,
                      style: TextStyle(
                        color: selected ? Colors.black : Colors.white70,
                        fontSize: 13,
                        fontWeight: selected ? FontWeight.bold : FontWeight.normal,
                      ),
                      textAlign: TextAlign.center,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                    ),
                  ),
                ),
              );
            }),
          ),

          const SizedBox(height: 12),

          // ── Seek bar ──
          SliderTheme(
            data: SliderTheme.of(context).copyWith(
              activeTrackColor: const Color(0xFF00B4FF),
              thumbColor: const Color(0xFF00B4FF),
              inactiveTrackColor: Colors.white24,
              overlayColor: const Color(0x2200B4FF),
            ),
            child: Slider(
              value: _duration > 0
                  ? _position.toDouble().clamp(0, _duration.toDouble())
                  : 0,
              max: _duration > 0 ? _duration.toDouble() : 1,
              onChanged: _isReady
                  ? (v) => _controller?.seekTo(Duration(seconds: v.toInt()))
                  : null,
            ),
          ),

          // ── Time / play-pause ──
          Row(
            children: [
              Text(
                '${_formatTime(_position)} / ${_formatTime(_duration)}',
                style: const TextStyle(color: Colors.white54, fontSize: 14),
              ),
              const Spacer(),
              // Pan left (for non-TV testing)
              IconButton(
                icon: const Icon(Icons.arrow_back_ios),
                color: Colors.white70,
                onPressed: _isReady
                    ? () => _controller?.panCamera(dx: -0.08, dy: 0)
                    : null,
              ),
              // Play / Pause
              IconButton(
                icon: Icon(_isPlaying ? Icons.pause : Icons.play_arrow),
                color: const Color(0xFF00B4FF),
                iconSize: 42,
                onPressed: _isReady
                    ? () => _isPlaying ? _controller?.pause() : _controller?.play()
                    : null,
              ),
              // Pan right
              IconButton(
                icon: const Icon(Icons.arrow_forward_ios),
                color: Colors.white70,
                onPressed: _isReady
                    ? () => _controller?.panCamera(dx: 0.08, dy: 0)
                    : null,
              ),
            ],
          ),
        ],
      ),
    );
  }
}
