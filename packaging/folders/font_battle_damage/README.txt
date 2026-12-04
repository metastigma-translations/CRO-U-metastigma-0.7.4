Chaos Rings Omega (CRO-U): the optional font for floating battle damage numbers.

Put one .ttf, .otf or .ttc file in this folder. The first usable font by filename is selected
at startup; it must contain all ten digits, 0 through 9. The font is used only for the numbers
that pop up over fighters when they take damage or receive healing.

The four original colour treatments (silver-blue, red-orange, grey and green), black outline,
digit spacing and per-digit bounce animation are retained by the renderer. The font line box is
fitted to the actual 0-9 glyph bounds, so decorative digits extending above hhea ascent are not
clipped at the top.

Leave this folder empty to keep the original atlas digits. The game checks this folder at startup,
not continuously during battle.
