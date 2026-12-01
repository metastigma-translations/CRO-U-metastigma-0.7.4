External music replacements

Put optional replacement tracks in this folder. Use the exact internal BGM resource name
listed below as the filename, with one of these extensions:
  .flac, .m4a, .mp3, .ogg or .opus

  bgm01, bgm02, bgm03, bgm04, bgm05, bgm06, bgm08, bgm09, bgm10, bgm11,
  bgm12, bgm13, bgm14, bgm15, bgm16, bgm17, bgm18, bgm19, bgm20, bgm21,
  bgm22, bgm23, bgm24, bgm25, bgm26, bgm27, bgm28, bgm29, bgm30,
  bgm41, bgm42, bgm43, bgm44, bgm45, bgm46, bgm47, bgm48, bgm49

Examples:
  music/bgm01.flac
  music/bgm02.mp3
  music/bgm03.ogg
  music/bgm04.opus
  music/bgm29.m4a

Supported formats:
- FLAC: native FLAC files.
- M4A: MP4 audio containing MPEG-4 AAC-LC or Apple Lossless (ALAC).
- MP3: MPEG-1/2/2.5 Layer III, including CBR and VBR streams.
- OGG: Ogg Vorbis (not Ogg Opus).
- OPUS: Ogg Opus.
- Mono and stereo are supported for FLAC, MP3, Vorbis and M4A; Ogg Opus is decoded
  to stereo at its native 48 kHz output rate.

Lookup and fallback:
- The game checks game folders in their normal search order.
- Within each folder, formats are tried in this order: FLAC, M4A, MP3, OGG Vorbis, Opus.
- A valid external replacement takes priority over the Vita, Android and built-in data copies.
- If a file is missing, unsupported or cannot be decoded, the next format/source is tried.
- Files are checked only when a track is requested, not continuously during playback.

Original track loop points are reused and scaled to the replacement's sample rate.
Tracks whose original loop table marks them as one-shot remain one-shot. The source audio
is not modified; this folder is optional.
