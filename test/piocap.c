/* piocap GPIO DIV [LINES TRIGGER]: a Raspberry Pi 5's pulse machine as a logic analyser, for test/pins.py: from the line's next rise, 288 looks DIV * 5 ns apart; prints how long
   the line was high, low, high ... in ns. With LINES (2 or 3, from GPIO up) each look is a digit,
   the lowest line its lowest bit, from a rise (or, TRIGGER negative, a fall) of the TRIGGERth of them, counted from 1. It only reads. gcc -O2 -o piocap piocap.c */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <misc/rp1_pio_if.h>
int main(int c, char **v) {
    int g = atoi(v[1]), div = atoi(v[2]), f = open("/dev/pio0", O_RDWR), sm = -1, at, n = 0, last = 1, run = 0; uint32_t w[16];
    int k = c > 3 ? atoi(v[3]) : 1, tr = c > 4 ? atoi(v[4]) : 1, x = abs(tr) - 1, full = 32 / k * k;
    struct rp1_pio_add_program_args p = {3, RP1_PIO_ORIGIN_ANY, {(uint16_t)((tr < 0 ? 0x20A0 : 0x2020) | x), (uint16_t)((tr < 0 ? 0x2020 : 0x20A0) | x), (uint16_t)(0x4000 | k)}};         /* wait 0 pin 0 | wait 1 pin 0 | in pins, 1 (round and round) */
    for(int i = 3; i >= 0 && sm < 0; i--) { struct rp1_pio_sm_claim_args a = {1 << i}; if(ioctl(f, PIO_IOC_SM_CLAIM, &a) >= 0) sm = i; }
    at = ioctl(f, PIO_IOC_ADD_PROGRAM, &p);
    if(f < 0 || sm < 0 || at < 0) { printf("none free\n"); return 1; }
    struct rp1_pio_sm_init_args s = {sm, at, {(uint32_t)div << 16, (uint32_t)(at + 2) << 12 | (uint32_t)(at + 2) << 7, 1u << 16 | 1u << 18 | 1u << 19 | 1u << 31 | (uint32_t)(full & 31) << 20, (uint32_t)g << 15}};
    struct rp1_pio_sm_set_enabled_args e = {1 << sm, 1, 0};
    if(ioctl(f, PIO_IOC_SM_INIT, &s) < 0 || ioctl(f, PIO_IOC_SM_SET_ENABLED, &e) < 0) { perror("sm"); return 1; }
    for(int j = 0; j < 3000 && n < 9; j++) {
        struct rp1_pio_sm_fifo_state_args q = {.sm = sm}; struct rp1_pio_sm_get_args t = {.sm = sm};
        if(ioctl(f, PIO_IOC_SM_FIFO_STATE, &q) < 0 || q.empty) { usleep(1000); continue; }
        if(n == 0 && !q.full) { usleep(300); j += 300; if(j < 2000) continue; }                    /* (all of it first: then the machine stands still) */
        if(ioctl(f, PIO_IOC_SM_GET, &t) >= 0) w[n++] = t.data;
    }
    if(n < 8) { printf("no rise\n"); return 1; }
    if(k > 1) { for(int i = 0; i < 8 * full / k; i++) putchar('0' + (w[i / (full / k)] >> (32 - full) >> i % (full / k) * k & ((1 << k) - 1))); printf("\n"); return 0; }
    for(int i = 0; i < 8 * 32; i++) { int b = w[i / 32] >> i % 32 & 1; if(b != last) { printf("%d ", run * div * 5); run = 0; last = b; } run++; }
    printf("\n");
    return 0;
}
