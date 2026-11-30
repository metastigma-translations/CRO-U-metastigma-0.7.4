Chaos Rings Omega (CRO-U): HD textures.

  export/  the game writes the pictures to upscale here: run it with --export-textures
  hd/      the upscaled pictures it reads: python3 tools/hd_textures.py <this folder's parent>
           (waifu2x / Real-ESRGAN; tools/ is in the source repository) - or your own, under the
           export's name: <hash>.png, or <hash>.dds (BC1-BC5, BC7 or 32-bit RGBA / BGRA)
  icons_items.png / .dds   four upper rows of item icons: crop window_hd pixels (0, 496)-(1024, 752)
  icons_round.png / .dds   two rows of round icons: crop (0, 752)-(1024, 880)
  icons_items2.png / .dds  five gold equipment icons: crop (512, 880)-(832, 944)
  icon_exclamation.png / .dds         NPC speech bubble: window_hd crop (936, 880)-(1024, 976), 88x96
  icon_exclamation_circle.png / .dds  circular "!" sign: window_hd crop (928, 392)-(1024, 488), 96x96
  icons_controls.png / .dds           five control icons (red return, cyan return, square, minus, fast-forward):
                                     four 64x64 cells from (736, 1984)-(992, 2048), then fast-forward
                                     from (672, 1696)-(736, 1760), packed into 320x64
  icons_field.png / .dds              MAP, CAMP, SAVE, encounters on/off; 5 centered 112x112 cells
                                     from window_hd: MAP (1024,776) 80x80; CAMP (904,1032) 112x112;
                                     SAVE (936,1152) 80x80; encounters on (936,1240) 80x80;
                                     encounters off (936,1328) 80x80; transparent padding, 560x112
  status_icons.png / .dds             element markers + battle status icons: crop (0, 1848)-(720, 1888)
  Character portraits remain in window_hd for now; their original 512x512 source texture names
  will be added when supplied. Each optional replacement is loaded independently and only while
  HD Textures is enabled. Keep the crops' original aspect ratios and alpha channel.

With textures/hd/ here, HD Textures is on by itself. Personal use only: they are made from
the game's art. The README's "HD textures".
