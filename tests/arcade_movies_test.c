/* Attract selection, native movie cues and sector isolation using synthetic discs. */
#include "arcade_movies.h"
#include "psx.h"
#include <assert.h>
#include <stdlib.h>

uint8_t *g_ram, g_scratch[1024];
int g_cache_isolated, g_log_level;
uint32_t g_watch_lo, g_watch_hi, g_rwatch_lo, g_rwatch_hi;
void rt_watch_hit(uint32_t a, uint32_t v, int s) { (void)a; (void)v; (void)s; abort(); }
void rt_rwatch_hit(uint32_t a) { (void)a; abort(); }
void rt_log(const char *fmt, ...) { (void)fmt; }
uint32_t mmio_read(uint32_t a, int s) { (void)a; (void)s; abort(); }
void mmio_write(uint32_t a, uint32_t v, int s) { (void)a; (void)v; (void)s; abort(); }
static bool present = true, streaming = true, bad_video, bad_audio, fail_reads;
static bool available[8] = {true, true};
static const uint32_t starts[] = {1000, 2000, 10000, 20000, 30000, 40000, 50000, 60000};
static const uint32_t lengths[] = {64, 128, 256, 256, 1200, 256, 256, 256};
static const uint32_t last_frames[] = {6, 12, 40, 40, 1000, 40, 40, 40};
bool arcade_disc_ready(void) { return present; }
int cd_xa_streaming(void) { return streaming; }
bool disc_find_file(const char *path, uint32_t *lba, uint32_t *size) {
    assert(!strcmp(path, "TITLE.IKI")); *lba = 100; *size = 2048 * 40; return true;
}
bool arcade_disc_find_file(const char *path, uint32_t *lba, uint32_t *size) {
    unsigned i;
    if (!strcmp(path, "MOVIE/NAMCO.IKI")) i = 0;
    else if (!strcmp(path, "MOVIE/ASOBI.IKI")) i = 1;
    else {
        unsigned n;
        assert(sscanf(path, "MOVIE/AM%u.IKI", &n) == 1 && n >= 1 && n <= 6);
        i = n + 1;
    }
    if (!available[i]) return false;
    *lba = starts[i]; *size = 2048 * lengths[i]; return true;
}
static void put32(uint8_t *p, uint32_t n) { for (int i = 0; i < 4; i++) p[i] = n >> (8 * i); }
bool arcade_disc_read_sector(uint32_t lba, uint8_t s[2352]) {
    if (fail_reads) return false;
    unsigned i;
    for (i = 0; i < 8; i++) if (lba - starts[i] < lengths[i]) break;
    assert(i < 8);
    unsigned offset = lba - starts[i];
    memset(s, i ? 0x42 : 0x31, 2352);
    s[16] = 1; s[17] = offset % 8 == 7 ? 7 : 0;
    s[18] = s[17] ? 0x64 : 0x48;
    if (bad_audio && s[17]) s[17] = 2;
    put32(s + 24, bad_video ? 0 : 0x80010160);
    put32(s + 32, offset ? last_frames[i] : 1);
    s[40] = 0x40; s[41] = 1; s[42] = 0xf0; s[43] = 0;
    return true;
}
static CPU request(void) {
    CPU c = {0}; c.r[4] = 0x80058028; c.r[5] = 0x80058060; c.r[31] = 0x801c7064;
    hook_arcade_movie_request(&c, 0);
    mem_w32(0x801a2384, c.r[4]); mem_w32(0x801a2364, 1);
    return c;
}
int main(void) {
    g_ram = calloc(1, PSX_RAM_SIZE); assert(g_ram);
    mem_w32(0x80058028 + 24, 0x00112233);
    mem_w32(0x80058028 + 52, 40);
    mem_w32(0x80058060 + 4, 1);
    mem_w32(0x80058060 + 8, 99);
    mem_w32(0x80058060 + 12, 512);
    assert(arcade_movies_init() && arcade_movies_ready());
    arcade_movies_set_enabled(true);
    assert(request().r[4] == 0x80058028); /* startup is always native */
    CPU c = request();
    assert(c.r[4] != 0x80058028 && c.r[5] == c.r[4] + 56);
    assert(mem_r32(c.r[4] + 24) == 0x00250300); /* LBA 100 -> absolute MSF 00:03:25 */
    assert(mem_r32(c.r[4] + 16) == 1 && mem_r32(c.r[4] + 28) == 64 * 2048);
    assert(mem_r32(c.r[4] + 48) == 100 && mem_r32(c.r[4] + 52) == 164 && mem_r32(c.r[5] + 8) == 5);
    assert(mem_r32(c.r[5] + 4) == 1 && mem_r32(c.r[5] + 12) == 512);
    CPU clock = {0}; clock.r[31] = 0x801c6d3c; clock.r[4] = 0x80078330;
    mem_w32(clock.r[4], 0x100);
    assert(filter_arcade_title_timeline(&clock, 0) && clock.r[2] == 1 && !mem_r32(clock.r[4]));
    clock.r[31] = 0x801c70cc; assert(!filter_arcade_title_timeline(&clock, 0));
    uint8_t s[2352], expected[2352]; memset(s, 0xa5, sizeof s);
    assert(arcade_movies_sector(100, s));
    for (unsigned j = 0; j < 16; j++) assert(s[j] == 0xa5); /* physical CD header never changes */
    assert(arcade_disc_read_sector(1000, expected) && !memcmp(s + 16, expected + 16, sizeof s - 16));
    assert(arcade_movies_sector(163, s)); /* extends beyond the original title's 40 sectors */
    assert(!arcade_movies_sector(99, s) && !arcade_movies_sector(164, s));
    arcade_movies_set_enabled(false);
    assert(arcade_movies_sector(100, s)); /* toggling mid-clip applies to the next request */
    streaming = false; assert(!arcade_movies_sector(100, s)); streaming = true;
    mem_w32(0x801a2364, 0x20000000); assert(!arcade_movies_sector(100, s));
    clock.r[31] = 0x801c6d3c; assert(!filter_arcade_title_timeline(&clock, 0));
    mem_w32(0x801a2364, 1);
    mem_w32(0x801a2384, 0x80058028); assert(!arcade_movies_sector(100, s));
    mem_w32(0x801a2384, c.r[4]);
    fail_reads = true; assert(!arcade_movies_sector(100, s)); fail_reads = false;
    assert(request().r[4] == 0x80058028); /* disabled */
    arcade_movies_set_enabled(true);
    c = request(); assert(mem_r32(c.r[4] + 52) == 228 && mem_r32(c.r[5] + 8) == 11);
    assert(request().r[4] == 0x80058028); /* native title between cycles */
    assert(request().r[4] != 0x80058028);
    c.r[4] = 0x8005813c; /* story/commercial requests clear the substitution */
    hook_arcade_movie_request(&c, 0); assert(!arcade_movies_sector(100, s));
    assert(mem_r32(0x80058028 + 52) == 40 && mem_r32(0x80058060 + 8) == 99);
    /* Invalid or missing optional media leave all native requests intact. */
    bad_video = true; assert(!arcade_movies_init()); bad_video = false;
    bad_audio = true; assert(!arcade_movies_init()); bad_audio = false;
    present = false; assert(!arcade_movies_init() && !arcade_movies_ready());
    request(); assert(request().r[4] == 0x80058028);
    present = true; available[0] = false; assert(arcade_movies_init());
    request(); assert(request().r[4] == 0x80058028);
    assert(request().r[4] != 0x80058028); /* other clip remains usable */
    /* All six TV-show movies, including AM03's 30-fps frame numbering, and both independent settings. */
    available[0] = true;
    for (unsigned i = 2; i < 8; i++) available[i] = true;
    assert(arcade_movies_init() && arcade_cutscenes_ready());
    arcade_movies_set_enabled(false); arcade_cutscenes_set_enabled(true);
    assert(arcade_cutscenes_enabled() && !arcade_movies_enabled());
    assert(request().r[4] == 0x80058028);
    for (unsigned i = 2; i < 8; i++) {
        c = request(); assert(c.r[4] != 0x80058028);
        assert(mem_r32(c.r[4] + 52) == 100 + lengths[i]);
        assert(mem_r32(c.r[5] + 8) == last_frames[i] - 1);
        assert(mem_r16(c.r[4] + 10) == (i == 4 ? 118 : 105));
        assert(arcade_movies_sector(100, s) && arcade_disc_read_sector(starts[i], expected));
        assert(!memcmp(s + 16, expected + 16, sizeof s - 16));
    }
    assert(request().r[4] == 0x80058028);
    arcade_cutscenes_set_enabled(false); assert(request().r[4] == 0x80058028);
    assert(arcade_movies_init()); arcade_movies_set_enabled(true); arcade_cutscenes_set_enabled(true);
    request();
    for (unsigned i = 0; i < 8; i++) {
        c = request(); assert(mem_r32(c.r[4] + 52) == 100 + lengths[i]);
    }
    assert(request().r[4] == 0x80058028);
    /* One absent Joe movie falls back to the native title without hiding the remaining movies. */
    available[4] = false; assert(arcade_movies_init() && arcade_cutscenes_ready());
    arcade_movies_set_enabled(false); request();
    assert(request().r[4] != 0x80058028 && request().r[4] != 0x80058028);
    assert(request().r[4] == 0x80058028);
    assert(request().r[4] != 0x80058028);
    free(g_ram); free(g_asset_ram);
    puts("arcade movies: OK");
    return 0;
}
