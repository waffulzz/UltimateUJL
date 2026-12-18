#pragma once
#include "recomp.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif
/* Discover movies on the imported arcade CD before starting the guest thread. */
bool arcade_movies_init(void);
bool arcade_movies_ready(void);
void arcade_movies_set_enabled(bool enabled);
bool arcade_movies_enabled(void);
bool arcade_cutscenes_ready(void);
void arcade_cutscenes_set_enabled(bool enabled);
bool arcade_cutscenes_enabled(void);
void hook_arcade_movie_request(CPU *c, uint32_t fn);
int filter_arcade_title_timeline(CPU *c, uint32_t fn);
int arcade_movies_sector(uint32_t lba, uint8_t sector[2352]);
#ifdef __cplusplus
}
#endif
