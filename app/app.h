#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PLAYROOM"
#define APP_SPLASH_RGB RGB(246, 215, 167)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 240u)
#define APP_FONT_CACHE 6144u
#define APP_SPLASH
#define APP_TOUCH
/* A grown-up ceiling: MASTER's top reaches about 70 % of the platform's full level. */
#define APP_GAIN(m) ((uint32_t)(((m) * (m)) >> 12) * 7u / 10u)

/* Nothing a child does is saved. The settings object stays reserved for a later grown-up corner. */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xCC000u, 0xDC000u}

void app_init(void);
void app_splash(void);
void app_ui_init(void);
void app_input_only(void);
void app_frame(void);
void app_render(int32_t *stereo, uint32_t frames, uint32_t master_q12);
void app_panic(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
