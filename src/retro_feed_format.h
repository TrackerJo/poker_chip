#ifndef RETRO_FEED_FORMAT_H
#define RETRO_FEED_FORMAT_H

#ifndef RETRO_FEED_SIZE
#define RETRO_FEED_SIZE 240
#endif

#if RETRO_FEED_SIZE != 240 && RETRO_FEED_SIZE != 466
#error "Retro feed supports 240 or 466 pixels per side"
#endif

#define RETRO_FEED_BYTES (RETRO_FEED_SIZE * RETRO_FEED_SIZE * 2)

#endif
