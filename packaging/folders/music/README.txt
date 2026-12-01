External music replacements

Put optional replacement tracks in this folder. Use the exact internal filename below,
with either .flac or .m4a:

  bgm01, bgm02, bgm03, bgm04, bgm05, bgm06, bgm08, bgm09, bgm10, bgm11,
  bgm12, bgm13, bgm14, bgm15, bgm16, bgm17, bgm18, bgm19, bgm20, bgm21,
  bgm22, bgm23, bgm24, bgm25, bgm26, bgm27, bgm28, bgm29, bgm30,
  bgm41, bgm42, bgm43, bgm44, bgm45, bgm46, bgm47, bgm48, bgm49

Examples:
  music/bgm01.flac
  music/bgm29.m4a

Supported formats:
- FLAC: native FLAC files.
- M4A: MP4 audio containing MPEG-4 AAC or Apple Lossless (ALAC).
- Mono and stereo sources are supported; the source sample rate is retained by SDL's audio stream.

When both formats exist for the same track in the same game folder, FLAC is preferred.
The game checks game folders in their normal search order. A valid external replacement
takes priority over the Vita, Android and built-in data copies. If a replacement is missing
or cannot be decoded, the game continues to the original source.

Original track loop points are reused and scaled to the replacement's sample rate.
Tracks whose original loop table marks them as one-shot remain one-shot. The source audio
is not modified; this folder is optional.
