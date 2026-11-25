/*
 * fnlib.c -- what the asm client (src/pmd85asm) takes from fujinet-lib: the
 * socket's open and close, the appkeys. Each a fastcall of one argument,
 * so the asm calls them with HL set. A key below 80H is the lobby's
 * (creator 1, app 1: the name, the server); 80H up is FujiBlast's own,
 * creator 8080H, app 1, key k-80H (the preferences). The link's
 * own traffic (status, read, write) is the asm's (dw.inc, net.inc): plain
 * DriveWire on the Becker port.
 */
#include <stdint.h>
#include <string.h>
#include "fujinet-network.h"
#include "fujinet-fuji.h"

uint8_t fb_akbuf[68];           /* a key's bytes (64 at most, NUL after) */

/* key k's namespace set: its key id within it */
static uint8_t ak_ns(uint8_t k)
{
    if (k & 0x80) {
        fuji_set_appkey_details(0x8080, 1, DEFAULT);
        return k & 0x7F;
    }
    fuji_set_appkey_details(1, 1, DEFAULT);
    return k;
}

/* key k into fb_akbuf: its length (0: none, or it failed) */
uint8_t fb_akread(uint8_t k) __z88dk_fastcall
{
    uint16_t count = 0;
    memset(fb_akbuf, 0, sizeof fb_akbuf);
    if (!fuji_read_appkey(ak_ns(k), &count, fb_akbuf))
        return 0;
    if (count > 64)
        count = 64;
    fb_akbuf[count] = 0;
    return (uint8_t)count;
}

/* key (H) = fb_akbuf's first L bytes */
void fb_akwrite(uint16_t kn) __z88dk_fastcall
{
    fuji_write_appkey(ak_ns((uint8_t)(kn >> 8)), kn & 255, fb_akbuf);
}

/* the socket "N:TCP://host:port/", read and write: its unit, or 0 */
uint8_t fb_open(const char *spec) __z88dk_fastcall
{
    uint8_t u;
    if (network_init() != FN_ERR_OK)
        return 0;
    u = network_unit(spec);
    if (network_open(spec, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    return u;
}

void fb_close(const char *spec) __z88dk_fastcall
{
    network_close(spec);
}
