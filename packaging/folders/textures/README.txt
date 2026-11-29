Chaos Rings Omega (CRO-U): HD textures.

  export/  the game writes the pictures to upscale here: run it with --export-textures
  hd/      the upscaled pictures it reads: python3 tools/hd_textures.py <this folder's parent>
           (waifu2x / Real-ESRGAN; tools/ is in the source repository) - or your own, under the
           export's name: <hash>.png, or <hash>.dds (BC1-BC5, BC7 or 32-bit RGBA / BGRA)
  window_icons.png / .dds  optional standalone icon atlas. It is built from window_hd.png:
           crop pixels (0, 496)-(1024, 976) to the left 1024x480 area, then pack the
           alert balloon from (1934, 1136)-(2048, 1250) at (1024, 0). Final source: 1152x480,
           transparent, 12:5 aspect. The game remaps only the icon rectangles from window_hd.

With textures/hd/ here, HD Textures is on by itself. Personal use only: they are made from
the game's art. The README's "HD textures".
