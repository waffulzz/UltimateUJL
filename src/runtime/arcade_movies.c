/* Optional attract and Joe Chin clips, streamed from the user's arcade CD through the native IKI player. */
#include "arcade_movies.h"
#include "psx.h"
#include <stdatomic.h>
#include <stdlib.h>

bool arcade_disc_ready(void);
bool arcade_disc_find_file(const char *, uint32_t *, uint32_t *);
bool arcade_disc_read_sector(uint32_t, uint8_t[2352]);
int cd_xa_streaming(void);

typedef struct { uint32_t lba, sectors, last_frame; unsigned volume; } Movie;
static const char *const movie_paths[] = {
    "MOVIE/NAMCO.IKI", "MOVIE/ASOBI.IKI", "MOVIE/AM01.IKI", "MOVIE/AM02.IKI",
    "MOVIE/AM03.IKI", "MOVIE/AM04.IKI", "MOVIE/AM05.IKI", "MOVIE/AM06.IKI"
};
static Movie movies[8], playing;
static atomic_bool enabled, cutscenes_enabled;
static bool title_seen;
static unsigned next_movie;
static uint32_t guest_descriptor, title_lba;

static uint32_t le32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static bool video_sector(const uint8_t *s) {
    return s[16] == 1 && s[17] == 0 && le32(s + 24) == 0x80010160 &&
           s[40] == 0x40 && s[41] == 1 && s[42] == 0xf0 && s[43] == 0;
}
static bool find_movie(const char *path, unsigned volume, Movie *movie) {
    Movie m = {.volume = volume}; uint32_t size; uint8_t s[2352];
    if (!arcade_disc_find_file(path, &m.lba, &size) || size % 2048) return false;
    m.sectors = size / 2048;
    if (m.sectors < 64 || m.sectors > 65536 ||
        !arcade_disc_read_sector(m.lba, s) || !video_sector(s) || le32(s + 32) != 1) return false;
    /* The native filter uses file 1, channel 7 for the movie's XA audio. */
    if (!arcade_disc_read_sector(m.lba + 7, s) || s[16] != 1 || s[17] != 7 || (s[18] & 0x24) != 0x24)
        return false;
    /* The files end in repeated video frames. Use their actual frame number, rather than the console
       title's fixed end cue or a size-derived duration (the arcade files have different lead-outs). */
    for (uint32_t i = m.sectors - 64; i < m.sectors; i++) {
        if (!arcade_disc_read_sector(m.lba + i, s)) return false;
        if (video_sector(s) && le32(s + 32) > m.last_frame) m.last_frame = le32(s + 32);
    }
    if (m.last_frame < 2 || m.last_frame > m.sectors) return false;
    *movie = m;
    return true;
}
bool arcade_movies_init(void) {
    memset(movies, 0, sizeof movies);
    memset(&playing, 0, sizeof playing);
    guest_descriptor = title_lba = next_movie = 0;
    title_seen = false;
    if (!arcade_disc_ready()) return false;
    /* Volumes from the board's file descriptors: AM03 uses 118, the other Joe movies 105. */
    static const unsigned volumes[] = {120, 105, 105, 105, 118, 105, 105, 105};
    for (unsigned i = 0; i < 8; i++) find_movie(movie_paths[i], volumes[i], &movies[i]);
    return arcade_movies_ready() || arcade_cutscenes_ready();
}
bool arcade_movies_ready(void) { return movies[0].sectors || movies[1].sectors; }
void arcade_movies_set_enabled(bool value) { atomic_store(&enabled, value); }
bool arcade_movies_enabled(void) { return atomic_load(&enabled); }
bool arcade_cutscenes_ready(void) {
    for (unsigned i = 2; i < 8; i++) if (movies[i].sectors) return true;
    return false;
}
void arcade_cutscenes_set_enabled(bool value) { atomic_store(&cutscenes_enabled, value); }
bool arcade_cutscenes_enabled(void) { return atomic_load(&cutscenes_enabled); }

void hook_arcade_movie_request(CPU *c, uint32_t fn) {
    (void)fn;
    guest_descriptor = 0;
    /* Only the menu's title-movie request. Story movies and commercials use this same player. */
    if (c->r[4] != 0x80058028 || c->r[5] != 0x80058060 || c->r[31] != 0x801c7064) return;
    bool startup = !title_seen;
    title_seen = true;
    const char *preview = getenv("UJL_ARCADE_MOVIE"); /* developer: watch one clip without waiting for a demo */
    int preview_slot = preview && !strcmp(preview, "namco") ? 0 : preview && !strcmp(preview, "asobi") ? 1 : -1;
    if (preview && strlen(preview) == 3 && preview[0] == 'a' && preview[1] == 'm' &&
        preview[2] >= '1' && preview[2] <= '6') preview_slot = preview[2] - '1' + 2;
    bool attract = arcade_movies_enabled() && arcade_movies_ready();
    bool joe = arcade_cutscenes_enabled() && arcade_cutscenes_ready();
    if ((startup && preview_slot < 0) || (!attract && !joe)) return;
    /* The board shows AM01..06 between attract demos. Retain the native startup and title between cycles. */
    unsigned playlist[9], count = 0;
    if (attract) { playlist[count++] = 0; playlist[count++] = 1; }
    if (joe) for (unsigned i = 2; i < 8; i++) playlist[count++] = i;
    playlist[count++] = 8; /* native title */
    unsigned slot = preview_slot >= 0 ? (unsigned)preview_slot : playlist[next_movie++ % count];
    if (slot == 8 || !movies[slot].sectors) return;
    uint32_t size;
    if (!disc_find_file("TITLE.IKI", &title_lba, &size)) return;
    uint32_t copy = rt_asset_alloc(56 + 36);
    if (!copy) return;
    for (unsigned i = 0; i < 56; i++) mem_w8(copy + i, mem_r8(c->r[4] + i));
    for (unsigned i = 0; i < 36; i++) mem_w8(copy + 56 + i, mem_r8(c->r[5] + i));
    playing = movies[slot];
    /* Supply a resolved CdFILE. The native resolver would otherwise search TITLE.IKI again and
       overwrite the extended end LBA with the console file's much shorter extent. */
    mem_w32(copy + 16, 1);
    mem_w16(copy + 10, playing.volume);
    uint32_t msf = title_lba + 150;
    unsigned positions[3] = {msf / 4500, msf / 75 % 60, msf % 75};
    for (unsigned i = 0; i < 3; i++) mem_w8(copy + 24 + i, (positions[i] / 10) * 16 + positions[i] % 10);
    mem_w8(copy + 27, 0);
    mem_w32(copy + 28, playing.sectors * 2048);
    mem_w32(copy + 48, title_lba);
    mem_w32(copy + 52, title_lba + playing.sectors);
    mem_w32(copy + 56 + 8, playing.last_frame - 1); /* movie_next_frame ends on frame > cue */
    c->r[4] = guest_descriptor = copy;
    c->r[5] = copy + 56;
    LOGI("arcade attract: %s (%u sectors, last frame %u)", movie_paths[slot] + 6,
         playing.sectors, playing.last_frame);
}

int arcade_movies_sector(uint32_t lba, uint8_t sector[2352]) {
    /* Latch the choice until this movie finishes, even if the UI setting changes during playback.
       The descriptor and stream-mode checks keep extended reads out of subsequent console file loads. */
    if (!guest_descriptor || mem_r32(0x801a2348 + 60) != guest_descriptor ||
        (mem_r32(0x801a2348 + 28) & 0x20000000) || !cd_xa_streaming()) return 0;
    uint32_t offset = lba - title_lba;
    if (offset >= playing.sectors) return 0;
    uint8_t source[2352];
    if (!arcade_disc_read_sector(playing.lba + offset, source)) return 0;
    /* Preserve the drive's physical sector address: GetlocL must still report the JP clock. */
    memcpy(sector + 16, source + 16, 2352 - 16);
    return 1;
}

int filter_arcade_title_timeline(CPU *c, uint32_t fn) {
    (void)fn;
    /* The console title's separate animation timeline raises its own stop event around frame 150.
       Hold only that timeline's clock while an arcade clip plays; the IKI decoder keeps its real clock. */
    if (c->r[31] != 0x801c6d3c || !guest_descriptor ||
        mem_r32(0x801a2384) != guest_descriptor || (mem_r32(0x801a2364) & 0x20000000)) return 0;
    mem_w32(c->r[4], 0);
    c->r[2] = 1;
    return 1;
}
