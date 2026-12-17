; ram.inc -- every byte of RAM the game keeps (z88dk's bss_user, after the
; program; tools/pmd85/memcheck.py checks the end against REPLY), and the
; link's reply window at a fixed page. Names are the Astrocade's
; (src/astrocade/src/ram.inc) wherever the logic is transcribed.

REPLY   EQU     7D00H           ; the link's READ lands here (a page: the
                                ;  decoder walks it with L); the stack is
                                ;  7E00H-7FFFH (REGISTER_SP)

VAR     MACRO   nm, sz
nm:     DEFS    sz
        ENDM

        SECTION bss_user

; ---- the state (src/proto.h's layout): ST + OFF_* ----------------------------------
        VAR     ST,STATE_SIZE
; while no state is live (the boot, the room list) it holds the table list
; and the room's URL
TBLS    EQU     ST              ; MAX_TABLES records of TABLE_REC
URLBUF  EQU     ST+MAX_TABLES*TABLE_REC ; key 0x10 as read (the boot)
URLMAX  EQU     STATE_SIZE-MAX_TABLES*TABLE_REC-1

; ---- time, input -------------------------------------------------------------------
        VAR     FRAMES,2        ; 60 Hz jiffies (CLOCK: from the 8253's 50 Hz)
        VAR     SEEN50,1        ; pmd_frames' low byte CLOCK last counted
        VAR     FIFTH,1         ; the 50 Hz frames to the next double jiffy
        VAR     LASTF,2         ; FRAMES when the loop last came round
        VAR     FRML,1          ; our frame clock (jiffies): the sum of DT
        VAR     FRMH,1
        VAR     DT,1            ; jiffies since the loop last came round (1-8)
        VAR     INDIR,1         ; directions held (D_*)
        VAR     PRVDIR,1        ; last frame's (a push is an edge)
        VAR     INBTN,1         ; SPACE or SHIFT held
        VAR     SHPREV,1        ; SHIFT as it was (INPOLL)
        VAR     EVBTN,1         ; it went down this frame
        VAR     EVKEY,1         ; a key went down this frame (K_*, ASCII)
        VAR     FLAGS,1         ; FL_*
        VAR     RNDS,2          ; RAND's seed
        VAR     T0,1            ; scratch: never across a call that says so
        VAR     T1,1
        VAR     T2,1
        VAR     T3,1
        IF      TESTSC
        VAR     TSTC,2          ; test.inc: the passes, the blasts
        VAR     WKP,1           ;  the walkers: where (0-160), going back,
        VAR     WKB,1
        VAR     WKT,1           ;  passes to the rows' blast, our way,
        VAR     WKD,1
        VAR     WKON,1          ;  the rows on fire, the next sound
        VAR     WKSN,1
        ENDIF

; ---- text ------------------------------------------------------------------------------
        VAR     TXST,1          ; the style (ST_*)
        VAR     NUMV,1          ; NUMAT's value
        VAR     NUMB,4          ;  and its digits

; ---- sound ------------------------------------------------------------------------------
        VAR     SNDQ,1          ; a sound queued (0FFH none)
        VAR     SNDLP,1         ; the round's music on (LOOP)
        VAR     GATEJ,1         ; the gated sound: its step's jiffies left (0: none)
        VAR     GATEP,2         ;  and its next step
        VAR     LEDJ,1          ; the red LED's jiffies left (0: off)
        VAR     BCON,1          ; the chatter going (sound.inc BCTICK)
        VAR     BCJ,1           ;  the jiffies to its next record (signed)
        VAR     BCP,2           ;  that record
        VAR     BCO,2           ;  its bar's place in BCHAT
        VAR     BCH,2           ;  the blip due this pass: the half-period
        VAR     BCN,1           ;   (0: none) and the count

; ---- the boot, the menus, the table ---------------------------------------------------
        VAR     MSGID,1         ; the boot's message
        VAR     FAILRM,1        ;  and E_FAIL's: the room forgotten too
        VAR     MYNAME,NAME_LEN+1       ; ASCII, NUL-padded
        VAR     SRVTBL,TABLE_LEN+1      ; the table's id, ASCII, NUL-padded
        VAR     MYSEAT,1        ; NONE: watching
        VAR     SHOWN,1         ; S_*: the screen at a table
        VAR     SHSEQ,1         ; the arena's round seq when it was entered
        VAR     JOINT,2         ; frames waiting for the first state
        VAR     RCOUNT,1        ; a count for a loop around calls

; ---- the link (net.inc) ------------------------------------------------------------------
        VAR     NKIND,1         ; NK_*: (the Astrocade's transaction out; 0 here)
        VAR     NLINK,1         ; NL_*
        VAR     NEVT,1          ; EV_*: what this frame's step brought
        VAR     NERR,1          ; an E frame's code
        VAR     NBW,2           ; bytes a STATUS said are waiting, not yet read
        VAR     TXF,1           ; TX_*: frames waiting to be sent
        VAR     ASEQ,1          ; the action: seq, kind, args (its frame's payload)
        VAR     AK,1
        VAR     A1,1
        VAR     A2,1
        VAR     SENTX,1         ; our move: x, y, dir|moving (the payload) ...
        VAR     SENTY,1
        VAR     SENTD,1
        VAR     MYWARP,1        ;  and the warp count it answers
        VAR     TAKEN,1         ; bytes taken from the link (mod 256)
        VAR     CREDITED,1      ; and told the server
        VAR     QUIET,2         ; frames since a good frame
        VAR     QPING,2         ; the same, mod PING_EVERY
        VAR     QASK,1          ; and mod ASK_AGAIN
        VAR     RHOLD,1         ; b0-6 frames to the next RESYNC, b7 one owed
        VAR     DLEFT,1         ; the READ's bytes not yet decoded
        VAR     DRPOS,1         ; the reply's offset of the next one
        VAR     DCODE,1         ; the COBS block's data bytes left
        VAR     DFLAG,1         ; DF_*
        VAR     D1,1            ; the two decoded bytes held back (the sums at
        VAR     D2,1            ;  a frame's end)
        VAR     DN,1            ; how many are held (0-2)
        VAR     FIDX,1          ; the frame's byte: 0 its type, then payload + 1
        VAR     FTYPE,1
        VAR     S1,1            ; the running Fletcher sums
        VAR     S2,1
        VAR     QST,1           ; a patch: 0 a run's offset next, 1 its length,
                                ;  2 in its bytes, 3 a bad run
        VAR     QOFF,1          ; the run's offset (C, E: the first byte; T: count)
        VAR     QLEN,1          ; its bytes left (T: the index)
        VAR     MFLAGS,1        ; MF_*
        VAR     MAPD,18         ; map tiles patched, a bit each (tile t: byte t/8,
                                ;  bit t%8): drawn at the next commit
        VAR     TBLN,1          ; T frames: the count (0FFH: none yet)
        VAR     TBLHAVE,1       ;  and the records in (a bit each)
        VAR     NBAD,1          ; the rigs': bad frames (saturating)
        VAR     NXFAIL,1        ;  exchanges that failed
        VAR     BADLOG,9        ;  the last bad frame's D1 D2 DN FIDX FTYPE S1 S2,
                                ;  DLEFT DRPOS
        VAR     NUNIT,1         ; the socket's N: unit (dw.inc)
        VAR     NOPEN,1         ;  and it is open (fujinet-lib's)
        VAR     SPEC,80         ;  its "N:TCP://host:port/"
        VAR     POLLT,1         ; FRAMES' low byte at the last STATUS
        VAR     DWR,4           ; a STATUS's answer, a WRITE's
        VAR     TXBUF,72        ; a WRITE's bytes (COBS frames: 63 at most)
        VAR     TXP,2           ;  and where the next goes

; ---- the arena -------------------------------------------------------------------------
        VAR     MVX,1           ; our walker (src/move.c): position, direction,
        VAR     MVY,1           ;  speed accumulator, the bomb it bumped
        VAR     MVDIR,1
        VAR     MVACC,1
        VAR     MVBUMP,1
        VAR     MOVED,1         ; it moved this jiffy
        VAR     PEND,1          ; our bomb, shown before the server has it
        VAR     PENDL,1         ;  and its frames left
        VAR     BUMPT,2         ; the frame of our last bump
        VAR     SENTT,2         ; and of our last move sent
        VAR     DISPX,4         ; where each seat is (units)
        VAR     DISPY,4
        VAR     DIET,4          ; a knocked-out seat's frames (0: none)
        VAR     MOVT,4          ; each mover's half-tile column as drawn (0FFH none)
        VAR     MOVHY,4         ;  and row
        VAR     WASALV,1        ; the alive mask at the last state
        VAR     LASTPH,1        ; the phase at the last state
        VAR     HUDTMR,1        ; the HUD as drawn: the timer,
        VAR     HUDCH,20        ;  its characters
        VAR     STATS,5         ; our stats as drawn
        VAR     DRAWN,TILES     ; each tile's code as drawn
        VAR     APHASE,1        ; the fuses' phase drawn (0-3)
        VAR     DTT,1           ; DRTILE's tile
; the screens at a table, the menus
        VAR     RESFIN,1        ; the trophies: the game's end?
        VAR     RESSEAT,1       ;  the winner
        VAR     RESROW,4        ;  each seat's row (0 none)
        VAR     RESTXE,1        ;  the timer's byte (after its text)
        VAR     RESTMR,1        ;  the timer shown
        VAR     SEL,1           ; a menu's choice
        VAR     NSEL,1          ;  of how many
        VAR     SELD,1          ;  and the one the cursor is drawn at
        VAR     TLASK,1         ; the room list: jiffies to asking again
        VAR     WSNAP,3+SEATS*NAME_LEN+1        ; the waiting room as drawn:
                                ;  rounds, host, seated, names, our seat
        VAR     TROSRC,2        ; TROPHIES: the trophy's art
; the bombers (spr.inc)
        VAR     WST,16          ; wanted: on, x, y, frame (4 a bomber)
        VAR     SST,32          ; on the screen: the same, its byte, where (8)
        VAR     SVB,54*SEATS    ; the bytes each XORed (spr.inc)
        VAR     SDART,2         ; SPRON: the frame's art
        VAR     SDFRM,1         ;  the frame
        VAR     SCMSK,1         ;  the byte columns its dots reach (colour)
        VAR     SAVSP,2         ; SBUILD, SXOR: the stack pointer
        VAR     SXBUF,2
        VAR     SXN,1           ;  SXOR18: the extra pair
        VAR     MIFOK,1         ; a MIF 85 answered (saa.inc MIFDET)
        VAR     SDEV,1          ; the sound on: 0 the beeper, 1 the MIF 85
        VAR     SAAV,5*6        ; saa.inc: the voices (NVOICE of VSZ)
        VAR     SAALF,1         ;  FRAMES when they last stepped
        VAR     MUSON,1         ;  the round's music going
        VAR     SAAOCT,3        ;  registers 16-18 (the octaves) as set, 22
        VAR     SAANZ,1         ;  (the noise rates), 20 (the tones on), 21
        VAR     SAAFEN,1        ;  (the noises on): in this order (SAAINIT)
        VAR     SAANEN,1
        VAR     SNOCT,1         ;  the note being set: octave, offset, loudness
        VAR     SNOFS,1
        VAR     SNAMP,1
        VAR     CMODE,1         ; the colours (colour.inc): 0 mono, 1 ColorACE, 2 RGBM
        VAR     CPAIR,14        ; the colour mode's tables (CSET: from CACE or
        VAR     TCOL,38         ;  CRGBM, CLEN bytes, in this order)
        VAR     SEATC,4
        VAR     SEATSTC,4
        VAR     HUDSTC,20
CLEN    EQU     80
        VAR     TCODE,1         ; TSRC's tile, BLIT16's colour
        VAR     BDST,2          ; BLIT16's place
        VAR     TXC,1           ; STYLE's colour
        VAR     LGM,1           ; LOGO: the block row's bit, the line's
        VAR     LGTOP,1         ;  first 2 (FFH), its attributes (letters,
        VAR     LGAL,1          ;  shadow), the left column, a shadow's
        VAR     LGAS,1          ;  dots
        VAR     LGLF,1
        VAR     LGT,1
        VAR     CBE,1           ; CBL, GLY1/2: this line's attribute,
        VAR     CBO,1           ;  the next's
        VAR     GLYN,1          ; GLY2's lines
        VAR     LFX,1           ; LIFTIF's box: left, past its right,
        VAR     LFR,1
        VAR     LFY,1           ;  top, past its bottom
        VAR     LFB,1
; a frame's scratch (play)
        VAR     PME,1           ; we walk this frame: a seat, alive, in play
        VAR     MSPEED,1        ; our speed level
        VAR     MSD,1           ; mv_step: the direction, units left, moved
        VAR     MSN,1
        VAR     MSMOV,1
        VAR     UDD,1           ; unit_step: dx or dy, the lane's offset
        VAR     UOFF,1
        VAR     TDA,1           ; try_dirs: the turn, on; the walker saved
        VAR     TDB,1
        VAR     TSX,1
        VAR     TSY,1
        VAR     TSA,1
        VAR     PFT,1           ; the tile under us
        VAR     PKK,1           ; we kick
        VAR     PMD,1           ; our move's dir|moving
        VAR     PJIF,1          ; the pass's jiffies
; a screen's own, or a step's (never two at once)
        VAR     WORK,80
; the rigs' pass counters (tools/pmd85/arena.py reads _pmd_passes and the
; draws after it: the passes that moved a bomber)
        PUBLIC  _pmd_passes
_pmd_passes: DEFS 2
        VAR     NDRAWS,2
        VAR     SFDREW,1        ; SPRFLUSH: a bomber moved

        SECTION code_user
