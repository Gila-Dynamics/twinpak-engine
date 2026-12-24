/* Twinpak engine glue for 8-bit console games: tetanes-core (MIT OR Apache-2.0,
 * https://github.com/lukexor/tetanes) through the small Rust wrapper in engine/nes.
 * This file is Twinpak's own code (MPL 2.0). */
#include <stdlib.h>
#include <string.h>

#include "twinpak.h"

struct Nes;
struct Nes* tpn_new(const uint8_t* rom, size_t len, float rate);
void tpn_free(struct Nes*);
void tpn_reset(struct Nes*);
int tpn_is_pal(struct Nes*);
void tpn_keys(struct Nes*, uint32_t keys);
void tpn_frame(struct Nes*, uint8_t* video);
size_t tpn_audio(struct Nes*, int16_t* out, size_t cap);
const uint8_t* tpn_blob(struct Nes*);
size_t tpn_save_read(struct Nes*);
int tpn_save_write(struct Nes*, const uint8_t* data, size_t len);
size_t tpn_state_save(struct Nes*);
int tpn_state_load(struct Nes*, const uint8_t* data, size_t len);
void tpn_cheats_clear(struct Nes*);
int tpn_cheat_add(struct Nes*, const char* code);

static struct Nes* nes(struct Slot* s) { return (struct Nes*) s->impl; }

static bool load(struct Slot* s, const uint8_t* rom, size_t size) {
	struct Nes* n = tpn_new(rom, size, (float) AUDIO_RATE);
	if (!n) return false;
	s->impl = n;
	s->pal = tpn_is_pal(n);
	s->width = 256; s->height = 240;
	return true;
}

static void unload(struct Slot* s) { if (s->impl) tpn_free(nes(s)); }
static void reset(struct Slot* s) { tpn_reset(nes(s)); }

static void setKeys(struct Slot* s, uint32_t k) {
	/* The app's first four bits (A B Select Start) match; the directions are in another order. */
	uint32_t out = k & 15;
	if (k & TP_UP) out |= 16;
	if (k & TP_DOWN) out |= 32;
	if (k & TP_LEFT) out |= 64;
	if (k & TP_RIGHT) out |= 128;
	tpn_keys(nes(s), out);
}

/* MAX_W is the picture's own width, so the engine can draw straight into the slot's buffer:
 * R G B A bytes are 0xAABBGGRR words. */
static void runFrame(struct Slot* s) { tpn_frame(nes(s), (uint8_t*) s->video); }

static int audioRead(struct Slot* s, int discard) {
	int n = (int) tpn_audio(nes(s), s->audio, AUDIO_CAP);
	return discard ? 0 : n;
}

static int copyBlob(struct Slot* s, size_t size) {
	if (!size) return 0;
	uint8_t* out = malloc(size);
	memcpy(out, tpn_blob(nes(s)), size);
	s->blob = out; s->blobSize = size; s->blobOwned = true;
	return (int) size;
}
static int saveRead(struct Slot* s) { return copyBlob(s, tpn_save_read(nes(s))); }
static int saveWrite(struct Slot* s, const uint8_t* data, size_t size) { return tpn_save_write(nes(s), data, size); }
static int stateSave(struct Slot* s) { return copyBlob(s, tpn_state_save(nes(s))); }
static int stateLoad(struct Slot* s, const uint8_t* data, size_t size) { return tpn_state_load(nes(s), data, size); }

static void cheatsClear(struct Slot* s) { tpn_cheats_clear(nes(s)); }
static int cheatAdd(struct Slot* s, const char* line) { return tpn_cheat_add(nes(s), line); }

const struct Backend tp_nes = { load, unload, reset, setKeys, runFrame, audioRead, saveRead, saveWrite, stateSave, stateLoad, cheatsClear, cheatAdd };
