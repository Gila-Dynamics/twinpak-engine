/* Twinpak engine glue, shared between twinpak_core.c (mGBA) and the other engines. MPL 2.0. */
#ifndef TWINPAK_H
#define TWINPAK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SLOTS 2
#define MAX_W 256
#define MAX_H 240
#define AUDIO_RATE 48000
#define AUDIO_CAP 4096 /* stereo frames */

/* Button bits as the app sends them. */
enum { TP_A = 1, TP_B = 2, TP_SELECT = 4, TP_START = 8, TP_RIGHT = 16, TP_LEFT = 32, TP_UP = 64, TP_DOWN = 128,
	TP_R = 256, TP_L = 512, TP_X = 1024, TP_Y = 2048 };

struct Slot;
/* An engine other than mGBA. Pictures go to slot->video as 0xAABBGGRR, MAX_W wide; sound to
 * slot->audio as interleaved stereo at AUDIO_RATE. saveRead / stateSave put a malloc'd buffer in
 * slot->blob (blobOwned = true) and return its size. */
struct Backend {
	bool (*load)(struct Slot*, const uint8_t* rom, size_t size);
	void (*unload)(struct Slot*);
	void (*reset)(struct Slot*);
	void (*setKeys)(struct Slot*, uint32_t keys);
	void (*runFrame)(struct Slot*);
	int (*audioRead)(struct Slot*, int discard);
	int (*saveRead)(struct Slot*);
	int (*saveWrite)(struct Slot*, const uint8_t* data, size_t size);
	int (*stateSave)(struct Slot*);
	int (*stateLoad)(struct Slot*, const uint8_t* data, size_t size);
	void (*cheatsClear)(struct Slot*);
	int (*cheatAdd)(struct Slot*, const char* line); /* one code; 1 when it was understood */
};

struct Slot {
	struct mCore* core;           /* mGBA, or NULL */
	const struct Backend* other;  /* another engine, or NULL */
	void* impl;                   /* that engine's own state */
	uint32_t* video;
	int16_t* audio;
	unsigned width, height;
	int pal;
	int skipDraw; /* the app does not need this frame's picture */
	void* blob; /* last buffer handed to JS (state or save data) */
	size_t blobSize;
	bool blobOwned;
};

void tp_drop_blob(struct Slot* s);
extern const struct Backend tp_snes;
extern const struct Backend tp_nes;
#endif
