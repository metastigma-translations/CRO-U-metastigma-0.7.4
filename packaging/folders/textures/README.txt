Chaos Rings Omega (CRO-U): HD textures.

  export/  the game writes the pictures to upscale here: run it with --export-textures
  hd/      the upscaled pictures it reads: python3 tools/hd_textures.py <this folder's parent>
           (waifu2x / Real-ESRGAN; tools/ is in the source repository) - or your own, under the
           export's name: <hash>.png, or <hash>.dds (BC1-BC5, BC7 or 32-bit RGBA / BGRA)
  icons_items.png / .dds   four upper rows of item icons: crop window_hd pixels (0, 496)-(1024, 752)
  icons_round.png / .dds   two rows of round icons: crop (0, 752)-(1024, 880)
  icons_items2.png / .dds  five gold equipment icons: crop (512, 880)-(832, 944)
  icon_exclamation.png / .dds  red exclamation balloon: crop window_hd pixels (936, 880)-(1024, 976), 88x96
  status_icons.png / .dds      element markers + battle status icons: crop (0, 1848)-(720, 1888)
  Character portraits remain in window_hd for now; their original 512x512 source texture names
  will be added when supplied. Each optional replacement is loaded independently and only while
  HD Textures is enabled. Keep the crops' original aspect ratios and alpha channel.

With textures/hd/ here, HD Textures is on by itself. Personal use only: they are made from
the game's art. The README's "HD textures".
