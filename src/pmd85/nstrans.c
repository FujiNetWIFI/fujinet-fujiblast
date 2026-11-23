/*
 * nstrans.c -- the link to the server on the PMD 85: an N:TCP socket on
 * the FujiNet, over DriveWire on the Becker port (fujinet-lib's bus/pmd85
 * speaks the CoCo's DriveWire there). The CoCo's (src/coco/nstrans.c),
 * with the Apple II's frame decoder in C (src/apple2/nstrans.c).
 *
 * fujinet-lib asks the FujiNet "ready?" before each part of a call; here a
 * call is one write and one read: the FujiNet answers its commands in
 * order and keeps a reply until it is asked for, so a command and the fetch
 * of its reply go out together (dw_call). The status (bytes waiting) is
 * asked at most every POLL_EVERY jiffies, at once again while a read left
 * bytes behind. If an answer doesn't come (src/pmd85/pmdio.asm gives up
 * after a second), the FujiNet is asked "ready?" (bus_ready) and the call
 * is tried again next time.
 *
 * The bytes go into a ring (256 bytes of video RAM's hidden columns:
 * pmdio.asm reads the port straight into it); nst_frame takes them up to a
 * frame's end, undoing the COBS, and checks the Fletcher sum (nst_cobs, in
 * pmdio.asm: in C it was a third of the arena's time). The server keeps no more
 * than 192 bytes unacknowledged, and we acknowledge only what nst_frame
 * took, so the ring can't overflow. The open and the close are
 * fujinet-lib's.
 */
#include <string.h>
#include "nstrans.h"
#include "plat.h"
#include "pmd85.h"
#include "fujinet-network.h"

void bus_ready(void);           /* fujinet-lib's */

#define OP_NET          0xE3
#define DW_GET_RESPONSE 0x01
#define DW_SEND_ERROR   0x02

#ifndef POLL_EVERY
#define POLL_EVERY 3
#endif
#define FMAX 136                /* an encoded frame, at most */
#define OMAX 64                 /* a frame we send, at most */
#define RMAX 128                /* bytes read at a time, at most */

uint8_t nst_buf[FMAX];
uint8_t nst_taken;

static char dev[72];
static uint8_t unit;                    /* the N: unit */
static uint8_t dwq[10];
uint8_t nst_rhead, nst_rtail;           /* the ring's (pmdio.asm's) */
#define rhead nst_rhead
#define rtail nst_rtail
uint8_t nst_obuf[OMAX], nst_olen;     /* the frame being sent (neta.asm's too) */
static uint8_t oover;
#define obuf nst_obuf
#define olen nst_olen
static uint8_t is_open, lost, garbled, more;
static uint16_t polled;

/* An N: command (its aux big-endian, as DriveWire has it; a write's data
 * after it), then the fetch of its answer (GET_RESPONSE, len bytes, or
 * SEND_ERROR, one), all written at once; the answer in one read, into
 * reply or (none) the ring. 1: it came; 0: it didn't. */
static uint8_t dw_call(uint8_t cmd, uint8_t aux, uint8_t *data, uint8_t fetch, uint8_t *reply, uint8_t len)
{
    dwq[0] = dwq[5] = OP_NET;
    dwq[1] = dwq[6] = unit;
    dwq[2] = cmd;
    dwq[3] = 0;
    dwq[4] = aux;
    dwq[7] = fetch;
    dwq[8] = 0;
    dwq[9] = len;
    pmd_dw_out(dwq, 5);
    if (data)
        pmd_dw_out(data, aux);
    pmd_dw_out(dwq + 5, 5);
    if (reply ? pmd_dw_in(reply, len) : pmd_ring_in(rhead, len))
        return 1;
    bus_ready();
    return 0;
}

/* bytes waiting, or 0; sets lost when the socket is closed */
static uint16_t waiting(void)
{
    uint8_t sr[4];                      /* bytes waiting (big-endian), connected, error */
    uint16_t bw;
    if (!dw_call('S', 0, 0, DW_GET_RESPONSE, sr, 4))
        return 0;
    bw = ((uint16_t)sr[0] << 8) | sr[1];
    if (!sr[2] && !bw) {
        lost = 1;
        return 0;
    }
    return bw;
}

uint8_t nst_open(const char *host, uint16_t port)
{
    char num[8], *q = num + 7;          /* ":port/" */
    uint8_t sr[4];
    nst_close();
    *q = 0;
    *--q = '/';
    do {
        *--q = '0' + port % 10;
        port /= 10;
    } while (port);
    *--q = ':';
    strcpy(dev, "N:TCP://");
    strncat(dev, host, sizeof(dev) - 16);
    strcat(dev, q);
    rhead = rtail = 0;
    memset(nst_dec, 0, sizeof nst_dec);
    olen = oover = lost = garbled = more = 0;
    nst_taken = 0;
    if (network_init() != FN_ERR_OK)
        return 0;
    unit = network_unit(dev);
    if (network_open(dev, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    /* a failed open answers fine here: the status tells */
    if (!dw_call('S', 0, 0, DW_GET_RESPONSE, sr, 4) || !sr[2]) {
        network_close(dev);
        return 0;
    }
    is_open = 1;
    polled = frame_count;
    nst_put(0);                 /* ends whatever came before: our first frame is clean */
    return 1;
}

void nst_close(void)
{
    if (is_open) {
        is_open = 0;
        network_close(dev);
    }
}

/* Gathered in obuf (no bus call comes between a frame's bytes), then sent
 * in one write at the frame's end (nst_flush; neta.asm's nst_send encodes a
 * whole frame into obuf and calls it itself). */
void nst_put(uint8_t c)
{
    if (olen < OMAX)
        obuf[olen++] = c;
    else
        oover = 1;
    if (!c)
        nst_flush();
}

void nst_flush(void)
{
    uint8_t e;
    pmd_tick();                 /* (sending a frame takes a while: see nst_frame) */
    if (!oover && is_open) {
        /* how it went: 1, the FujiNet's SUCCESS (a write without this
         * fetch stalls the link, on the CoCo) */
        e = 0;
        if (!dw_call('W', olen, obuf, DW_SEND_ERROR, &e, 1) || e != 1)
            garbled = 1;
    }
    olen = oover = 0;
}

/* Fill the ring from the socket (a status, then a read if bytes wait). */
static void poll(void)
{
    uint16_t bw;
    uint8_t room, n;
    if (!is_open || (!more && (uint16_t)(frame_count - polled) < POLL_EVERY))
        return;
    polled = frame_count;
    more = 0;
    bw = waiting();
    if (!bw)
        return;
    room = 255 - (uint8_t)(rhead - rtail);
    if (room > RMAX)
        room = RMAX;
    if (!room)
        return;
    n = bw > room ? room : (uint8_t)bw;
    if (bw > n)
        more = 1;
    if (!dw_call('R', n, 0, DW_GET_RESPONSE, 0, n)) {
        garbled = 1;            /* the FujiNet took them from the socket all the same */
        return;
    }
    rhead += n;
}

uint8_t nst_frame(void)
{
    /* (net.c takes in every frame waiting at once, more than the 8253's
     * 32 ms in a busy arena: the clock is kept up a frame at a time) */
    pmd_tick();
    poll();
    return nst_cobs();
}

uint8_t nst_lost(void)
{
    return lost;
}

uint8_t nst_garbled(void)
{
    uint8_t g = garbled;
    garbled = 0;
    return g;
}

void nst_pause(void)
{
}

void nst_resume(void)
{
}
