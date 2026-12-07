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
  button_up.png / .dds                 menu's up-arrow button: window_hd crop (1712, 28)-(1876, 84), 164x56
  button_down.png / .dds               menu's down-arrow button: crop (1880, 28)-(2044, 84), 164x56
  star_black.png / .dds                black star: crop (1960, 0)-(1988, 28), 28x28
  star.png / .dds                      gold star: crop (1988, 0)-(2016, 28), 28x28
  text_panel_wide.png / .dds            wide dark text panel: window_hd crop (0, 1408)-(960, 1600), 960x192
  text_panel_dark.png / .dds            dark text panel: crop (0, 1600)-(512, 1696), 512x96
  text_panel_highlight.png / .dds       cyan-highlighted text panel: crop (512, 1600)-(1024, 1696), 512x96
  text_panel_light.png / .dds           light text panel: crop (0, 1696)-(672, 1832), 672x136
  These sprites retain the menu's logical destination size. The renderer projects that rectangle to
  the current drawable/window resolution (including 4K); an upscaled PNG/DDS is sampled down only
  to that current output size, never fixed to the atlas texel dimensions or Vita 960x544.
  BC1/BC3 DDS are expanded only for these sprites so Vulkan/OpenGL can generate and sample runtime
  mipmaps; other BC DDS textures keep their native compressed upload path.
  face_board_0.png / .dds   stat-card background for the Vieg / Olgar pair (3.15:1 shape)
  face_board_2.png / .dds   stat-card background for the Vieg / Dante pair (3.15:1 shape)
  face_logo_29..32.png / .dds  HD replacement for the large left portrait on stat cards (1:1 shape)
  These named card images are optional, loaded from this hd/ folder only while HD Textures is on.
  When a named image is absent, the game keeps its original window_hd atlas artwork. PNG is used
  when DDS is absent; the source resolution is not fixed, but each image must keep its stated shape.

With textures/hd/ here, HD Textures is on by itself. Personal use only: they are made from
the game's art. The README's "HD textures".
