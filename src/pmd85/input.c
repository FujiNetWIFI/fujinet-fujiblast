/*
 * input.c -- the PMD 85's keyboard.
 *
 * Keys: the arrows walk (up is also |<-, down ->|; Q A O P too), SPACE is
 * the button, EOL ends a name, K0 is ESC (leaves the table), DEL rubs out,
 * M turns the sound off and on.
 *
 * The keyboard is 15 columns of 5 keys (src/pmd85/pmdio.asm reads them
 * all each pass). Held keys make the stick; a key that went down since the
 * last pass is the pass's key (ev_key), one a pass. No interrupt scans it:
 * a tap shorter than a pass can be missed.
 */
#include "input.h"
#include "pmd85.h"

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

static uint8_t btn_prev, btn_latch, key_latch;

/* pmd_kscan's key numbers (column * 5 + bit) as keys (fujinet-lobby's PMD 85
 * table, unshifted, in capitals): 27 K0, 13 EOL, 8 DEL, ' ' SPACE; 0 the rest.
 * The keys that walk are pmdio.asm's. */
static const char keys[] =
    "\0331QA "  "\0" "2WSY"  "\0" "3EDX"  "\0" "4RFC"  "\0" "5TGV"
    "\0" "6ZHB"  "\0" "7UJN"  "\0" "8IKM"  "\0" "9OL,"  "\0" "0P;."
    "\0" "_@:/"  "\0\0\0\0\0"  "\0\0\0\0\0"       /* K11; WRK INS LEFT |<- */
    "\0\010\0\0\015"                          /* C-D DEL UP END EOL */
    "\0\0\0\0\015";                           /* CLR RCL RIGHT ->| EOL */

void input_init(void)
{
    pmd_kscan();                        /* (keys held at the start are not presses) */
}

void input_poll(void)
{
    uint8_t k = pmd_kscan(), dir = pmd_dir, btn = pmd_btn;

    if (k != 255 && key_latch == KEY_NONE) {
        if (keys[k] == ' ')
            btn_latch = 1;              /* SPACE: the button, however short */
        else
            key_latch = keys[k];
    }
    if (inp_hook) {
        dir = inp_hook_dir;
        btn = inp_hook_btn;
        if (inp_hook_key) {
            key_latch = inp_hook_key;
            inp_hook_key = 0;
        }
    }
    inp_dir = dir;
    inp_btn = btn;
    if (btn && !btn_prev)
        btn_latch = 1;
    btn_prev = btn;
}

void input_take(void)
{
    ev_btn = btn_latch;
    btn_latch = 0;
    ev_key = key_latch;
    key_latch = KEY_NONE;
}
