dnl nirvana_cfg.m4 -- FujiBlast's NIRVANA+ configuration (nirvana.asm.m4 includes it).
divert(-1)

# Rows drawn in multicolour, from row 1 (row 0 never is: the HUD's). 22: the
# arena's; its bottom wall (row 23) is two colours a cell anyway, and a row
# fewer gives the game about 1.8K T-states a frame more.
define(`__NIRVANAP_TOTAL_ROWS', 22)

# Z88DK_FOR(VAR, FROM, TO, STMT): STMT for VAR from FROM to TO (none if FROM
# is past TO), as z88dk's src/m4/z88dk.m4 has it.
define(`Z88DK_FOR', `ifelse(eval(`($2) <= ($3)'), `1',
   `pushdef(`$1')_Z88DK_FOR(eval(`$2'), eval(`$3'),
      `define(`$1',', `)$4')popdef(`$1')')')
define(`_Z88DK_FOR',
   `$3`$1'$4`'ifelse(`$1', `$2', `',
      `$0(incr(`$1'), `$2', `$3', `$4')')')

divert(0)dnl
; the assembler's half of the configuration
defc __SPECTRUM = 1                     ; a Spectrum's timing (48K or 128K), not a Pentagon's
defc __SPECTRUM_PENTAGON = 32
defc __NIRVANAP_OPTIONS = 3             ; wide draw and wide sprites: 6 sprites of 24x16
defc `__NIRVANAP_TOTAL_ROWS' = __NIRVANAP_TOTAL_ROWS
defc __NIRVANAP_TILE_IMAGES = 0         ; (set at run time: _NIRVANAP_TILE_IMAGES)
defc __NIRVANAP_WIDE_IMAGES = 0         ; (_NIRVANAP_WIDE_IMAGES)
defc __NIRVANAP_CHAR_TABLE = 0          ; (_NIRVANAP_CHAR_TABLE)
