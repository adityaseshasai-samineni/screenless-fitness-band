/* SPDX-License-Identifier: Apache-2.0
 * The raw signal log (lib/loop0/lp0_raw) through the NOR shim (src/nor.c) on a strict model of a NOR chip:
 * programming only into erased bytes, 64 KB erases, power cuts in the middle of either.
 * Parts follow loop0 firmware/tests/test_nand.c, Copyright 2026 Het Bhavsar (Apache-2.0). CHANGED: NOR, our rates. */
#include "lp0_raw.h"
#include "nor.h"
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
static int all, bad;
#define CHECK(c, ...)                        \
    do {                                     \
        all++;                               \
        if (!(c) && ++bad < 20) {            \
            printf("FAILED line %d: ", __LINE__); \
            printf(__VA_ARGS__);             \
            printf("\n");                    \
        }                                    \
    } while (0)

#define MB (1024u * 1024u)
static uint8_t chip[14 * MB];
static uint32_t size;
static int cut = -1, off, erases, dirty_writes, bad_args;
static uint64_t bytes_written;
static int n_read(uint32_t a, void *b, size_t n) {
    if (off || a + n > size)
        return -1;
    memcpy(b, chip + a, n);
    return 0;
}
static int n_write(uint32_t a, const void *b, size_t n) {
    if (off || a + n > size)
        return -1;
    size_t k = n;
    if (cut == 0)
        k = (size_t)rand() % n, off = 1; /* the power goes half way */
    if (cut > 0)
        cut--;
    for (size_t i = 0; i < k; i++) {
        if (chip[a + i] != 0xFF)
            dirty_writes++;
        chip[a + i] &= ((const uint8_t *)b)[i];
    }
    bytes_written += k;
    return off ? -1 : 0;
}
static int n_erase(uint32_t a, size_t n) {
    if (off)
        return -1;
    if (a % NOR_BLOCK || n != NOR_BLOCK || a + n > size) {
        bad_args++;
        return -1;
    }
    size_t k = n;
    if (cut == 0)
        k = (size_t)rand() % n, off = 1;
    if (cut > 0)
        cut--;
    memset(chip + a, 0xFF, k);
    erases++;
    return off ? -1 : 0;
}
static nor_t nor = {n_read, n_write, n_erase, 0};
static lp0_nand_t nand;
static lp0_raw_t R;
static int boot(void) {
    off = 0;
    cut = -1;
    nor.size = size;
    nor_nand(&nor, &nand);
    lp0_raw_open(&R, &nand);
    int t = 0;
    for (; R.state == LP0_RAW_SCANNING && t < 1000; t++)
        lp0_raw_tick(&R);
    return t;
}
typedef struct {
    int ppg, acc, ecg;
    uint32_t t0, time;
    uint32_t v[1100], at[1100];
    int16_t uv[2100];
    uint32_t uv_at[2100];
} page_t;
static page_t P;
/* reads one page the way the phone does and checks everything in it. Sample j of a run: j * 1000000 / rate us */
static bool page(uint32_t seq) {
    static uint8_t b[4096];
    int n = lp0_raw_length(&R, seq);
    if (n < 0 || lp0_raw_get(&R, seq, 0, b, (size_t)n))
        return false;
    uint32_t crc, s, magic;
    uint16_t used;
    memcpy(&magic, b, 4), memcpy(&s, b + 4, 4), memcpy(&P.time, b + 8, 4), memcpy(&P.t0, b + 12, 4), memcpy(&crc, b + 16, 4), memcpy(&used, b + 20, 2);
    if (magic != LP0_RAW_MAGIC || s != seq || used != n - 28 || lp0_crc32(0, b + 28, used) != crc)
        return false;
    P.ppg = P.acc = P.ecg = 0;
    for (int i = 28; i < n;) {
        int k = b[i], c = b[i + 1], w = k == 1 ? 4 : k == 2 ? 6 : 2, hz = k == 3 ? 256 : 32;
        int16_t dt;
        memcpy(&dt, b + i + 2, 2);
        i += 4;
        if (k < 1 || k > 3 || i + c * w > n)
            return false;
        for (int j = 0; j < c; j++, i += w) {
            uint32_t t = P.t0 + (uint32_t)dt + (uint32_t)((uint64_t)j * 1000000u / hz / 1000u);
            if (k == 1)
                memcpy(&P.v[P.ppg], b + i, 4), P.at[P.ppg++] = t;
            else if (k == 2)
                P.acc++;
            else
                memcpy(&P.uv[P.ecg], b + i, 2), P.uv_at[P.ecg++] = t;
        }
    }
    return true;
}
static uint32_t n32; /* light samples given so far */
static uint32_t T(uint32_t i) { return 5000 + (uint32_t)((uint64_t)i * 1000 / 32); }
static uint32_t gap_ms;
static void run(int samples, bool ecg) { /* one round per light sample, as main.c */
    for (int i = 0; i < samples; i++, n32++) {
        uint32_t t = T(n32) + gap_ms;
        lp0_raw_tick(&R);
        lp0_raw_ppg(&R, t, n32);
        lp0_raw_acc(&R, t, 0.5f, -1, 2);
        if (ecg) {
            int16_t e[8];
            for (int k = 0; k < 8; k++)
                e[k] = (int16_t)((n32 * 8 + k) % 30011);
            lp0_raw_ecg(&R, t, e, 8);
        }
    }
}
static uint8_t whole[4096];
static uint32_t got_pages, got_end;
static int rx_status;
static void send(lp0_dev_t *d, const uint8_t *f, size_t n) {
    (void)d;
    if (f[0] & 128)
        rx_status = f[3];
    if (f[0] == LP0_EVT_RAW_PART) {
        int o = f[7] | f[8] << 8;
        memcpy(whole + o, f + 9, n - 11);
        got_pages += o == 0;
    }
    if (f[0] == LP0_EVT_RAW_END)
        memcpy(&got_end, f + 3, 4);
}
static bool room(lp0_dev_t *d) { (void)d; return true; }

int main(void) {
    srand(3);
    /* block counts, also not divisible by 8 */
    for (uint32_t blocks = 2; blocks <= 21; blocks++) {
        size = blocks * NOR_BLOCK + 123; /* a remainder is not used */
        memset(chip, 0x5A, size);        /* a chip full of something else */
        dirty_writes = 0;
        boot();
        CHECK(R.state == LP0_RAW_READY && R.blocks == blocks && R.next == 0, "%u blocks: state %d, %u", blocks, R.state, R.blocks);
        uint32_t from = R.next;
        for (uint32_t i = 0; i < blocks * 16 * 3; i++) {
            run(1, false);
            lp0_raw_flush(&R);
        }
        uint32_t held = R.next - lp0_raw_first(&R);
        CHECK(R.next - from == blocks * 48 && held > (blocks - 1) * 16 && held <= blocks * 16, "%u blocks: held %u", blocks, held);
        for (uint32_t s = lp0_raw_first(&R); s < R.next; s++)
            CHECK(page(s) && P.ppg == 1, "%u blocks: page %u", blocks, s);
        uint32_t nx = R.next, first = lp0_raw_first(&R);
        boot();
        CHECK(R.next == nx && lp0_raw_first(&R) == first, "%u blocks: same after a restart", blocks);
        CHECK(!dirty_writes && !bad_args, "%u blocks: %d bytes written over, %d bad erases", blocks, dirty_writes, bad_args);
    }

    /* every sample comes back with its time, 40 minutes with a recording of 30 s */
    size = 8 * MB;
    memset(chip, 0xFF, size);
    n32 = 0;
    dirty_writes = 0;
    boot();
    R.epoch = 1800000000;
    bytes_written = 0;
    run(32 * 2400, false);
    uint32_t plain_pages = R.next;
    run(32 * 30, true);
    lp0_raw_flush(&R);
    uint32_t i = 0, k = 0;
    for (uint32_t s = lp0_raw_first(&R); s < R.next; s++) {
        CHECK(page(s), "page %u", s);
        CHECK(P.time == 1800000000 + P.t0 / 1000, "page time");
        for (int j = 0; j < P.ppg; j++, i++)
            CHECK(P.v[j] == i && (int32_t)(P.at[j] - T(i)) >= -1 && (int32_t)(P.at[j] - T(i)) <= 1, "light %u at %u want %u", i, P.at[j], T(i));
        for (int j = 0; j < P.ecg; j++, k++) {
            uint32_t q = 32 * 2400 * 8 + k; /* its index among all ECG samples given */
            uint32_t want = T(q / 8) - (7 - q % 8) * 1000 / 256;
            CHECK(P.uv[j] == (int16_t)(q % 30011) && (int32_t)(P.uv_at[j] - want) >= -3 && (int32_t)(P.uv_at[j] - want) <= 3, "ECG %u at %u want %u", k, P.uv_at[j], want);
        }
    }
    CHECK(i == 32 * 2430 && k == 256 * 30 && !R.lost, "%u light, %u ECG samples", i, k);
    double per_s = plain_pages * 4096.0 / 2400;
    double hours = 14.0 * MB / per_s / 3600;
    printf("raw log: %.0f bytes a second (light + motion); 14 MB holds %.1f hours\n", per_s, hours);
    CHECK(hours > 10, "capacity");

    /* a gap keeps its place */
    uint32_t from = R.next;
    run(10, false);
    gap_ms += 3000;
    uint32_t first_after = n32;
    run(10, false);
    lp0_raw_flush(&R);
    CHECK(page(from) && P.ppg == 20 && (int32_t)(P.at[10] - (T(first_after) + gap_ms)) == 0, "gap");

    /* power cuts, in writes and in erases */
    size = 6 * NOR_BLOCK;
    memset(chip, 0xFF, size);
    boot();
    for (int c = 0; c < 600; c++) {
        uint32_t was = R.next, sure = R.next;
        cut = rand() % 6;
        while (!off) {
            sure = R.next;
            run(rand() % 60 + 1, false);
            lp0_raw_flush(&R);
            if (R.next > was + 40)
                cut = 0;
        }
        boot();
        CHECK(R.state == LP0_RAW_READY && R.next >= sure, "numbers went back: %u after %u", R.next, sure);
        /* a cut erase takes the oldest block with it, nothing newer */
        for (uint32_t s = was; s < sure; s++)
            CHECK(page(s), "cut %d: page %u written before the cut", c, s);
        uint32_t p = R.next;
        run(30, false);
        lp0_raw_flush(&R);
        CHECK(page(p) && P.ppg == 30, "cut %d: page after the cut", c);
    }
    printf("raw log: 600 power cuts, ring wrapped to page %u\n", R.next);

    /* download and erase over the protocol, one erase per tick */
    lp0_safety_t sf = {0};
    lp0_dev_t d = {.send = send, .room = room, .raw = &R, .safety = &sf};
    uint8_t b[64], rd[8], er[4] = {0x53, 0x41, 0x52, 0x45};
    for (int p = 0; p < 8; p++) { /* whole pages at the end: the page a cut was writing is skipped, not sent */
        run(1, false);
        lp0_raw_flush(&R);
    }
    uint32_t want = R.next - 5, cnt = 0xFFFFFFFF;
    memcpy(rd, &want, 4), memcpy(rd + 4, &cnt, 4);
    lp0_receive(&d, b, lp0_frame(b, LP0_CMD_RAW_READ, 1, rd, 8));
    while (lp0_raw_pump(&d, 4)) {
    }
    int len = lp0_raw_length(&R, R.next - 1);
    static uint8_t last[4096];
    CHECK(!rx_status && got_pages == 5 && got_end == R.next && len > 0 && !lp0_raw_get(&R, R.next - 1, 0, last, (size_t)len) && !memcmp(last, whole, (size_t)len), "download: %u pages", got_pages);
    int e0 = erases;
    lp0_receive(&d, b, lp0_frame(b, LP0_CMD_RAW_ERASE, 2, er, 4));
    CHECK(!rx_status && erases == e0 && lp0_raw_first(&R) == R.next, "erase returns at once, old pages gone");
    uint32_t nx = R.next;
    int most = 0, ticks = 0;
    for (; R.state == LP0_RAW_ERASING && ticks < 100; ticks++) {
        int e1 = erases;
        lp0_raw_tick(&R);
        most = erases - e1 > most ? erases - e1 : most;
    }
    CHECK(R.state == LP0_RAW_READY && most == 1 && ticks >= 5, "%d ticks, at most %d erases in one", ticks, most);
    run(100, false);
    lp0_raw_flush(&R);
    for (uint32_t s = nx; s < R.next; s++)
        CHECK(page(s), "after the erase");
    /* room for a recording: the erase happens at the request, none while the pages fill */
    for (int fill = 0; fill < LP0_RAW_PAGES; fill++) {
        for (int p = 0; p < 1 + fill % 3; p++)
            run(1, false), lp0_raw_flush(&R);
        lp0_raw_reserve(&R, 12);
        uint32_t s0 = R.next;
        int e1 = erases;
        for (int p = 0; p < 12; p++)
            run(1, false), lp0_raw_flush(&R);
        CHECK(erases == e1 && R.next == s0 + 12, "reserve: %d erases, %u pages", erases - e1, R.next - s0);
        for (uint32_t s = s0 - 1; s < R.next; s++)
            CHECK(page(s), "page %u after a reserve", s);
    }
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
