#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
/* The simulator keeps all app screens and their styles resident. */
#define LV_MEM_SIZE (256 * 1024U)
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_DEFAULT &lv_font_montserrat_28

#define LV_USE_LOG 1
#define LV_LOG_PRINTF 1
#define LV_USE_SNAPSHOT 1

#define LV_USE_SDL 1
#define LV_SDL_INCLUDE_PATH "SDL.h"
#define LV_SDL_BACKEND LV_SDL_BACKEND_SW
#define LV_SDL_ACCELERATED 0

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif
