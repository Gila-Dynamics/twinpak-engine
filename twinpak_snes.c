/* Twinpak engine glue for 16-bit games: LakeSnes (MIT, https://github.com/dinkc64/LakeSnes) with
 * engine/patches/lakesnes.patch. This file is Twinpak's own code (MPL 2.0). */
#include <stdlib.h>
#include <string.h>

#include "twinpak.h"
#include "snes.h"

/* Cheat codes: a code is an address and a byte. Codes for work memory (7E/7F) are written after
 * every frame; codes for the cartridge change its program bytes until they are cleared. */
#define MAX_CHEATS 64
struct Cheat { uint32_t adr; uint8_t val; bool rom; uint32_t offset; uint8_t old; };
struct Game { Snes* snes; struct Cheat cheats[MAX_CHEATS]; int count; };

static struct Game* game(struct Slot* s) { return (struct Game*) s->impl; }
static Snes* snes(struct Slot* s) { return game(s)->snes; }

static bool load(struct Slot* s, const uint8_t* rom, size_t size) {
	Snes* n = snes_init();
	if (!n) return false;
	if (!snes_loadRom(n, rom, (int) size)) { snes_free(n); return false; }
	struct Game* g = calloc(1, sizeof(struct Game));
	g->snes = n;
	s->impl = g;
	s->pal = n->palTiming ? 1 : 0;
	s->width = 256; s->height = 224;
	return true;
}

static void unload(struct Slot* s) { if (s->impl) { snes_free(snes(s)); free(s->impl); } }
static void reset(struct Slot* s) { snes_reset(snes(s), false); }

static void setKeys(struct Slot* s, uint32_t k) {
	/* Controller bit order: B Y Select Start Up Down Left Right A X L R. */
	static const uint32_t order[12] = { TP_B, TP_Y, TP_SELECT, TP_START, TP_UP, TP_DOWN, TP_LEFT, TP_RIGHT, TP_A, TP_X, TP_L, TP_R };
	uint16_t state = 0;
	for (int i = 0; i < 12; i++) if (k & order[i]) state |= 1 << i;
	snes(s)->input1->currentState = state;
}

static void runFrame(struct Slot* s) {
	Snes* n = snes(s);
	Ppu* p = n->ppu;
	p->skipRender = s->skipDraw != 0;
	snes_runFrame(n);
	struct Game* g = game(s);
	for (int i = 0; i < g->count; i++) if (!g->cheats[i].rom) n->ram[g->cheats[i].adr & 0x1ffff] = g->cheats[i].val;
	if (s->skipDraw) return;
	/* The engine draws 512 wide (two entries per dot) as 0x00RRGGBB; the app wants 256 wide 0xAABBGGRR.
	 * The second entry of each pair is the main screen. */
	int lines = p->frameOverscan ? 239 : 224;
	int from = (!p->frameInterlace && !p->evenFrame) ? 239 : 0;
	for (int y = 0; y < lines; y++) {
		const uint32_t* src = (const uint32_t*) &p->pixelBuffer[(y + from) * 2048];
		uint32_t* dst = s->video + y * MAX_W;
		for (int x = 0; x < 256; x++) {
			uint32_t c = src[x * 2 + 1];
			dst[x] = 0xff000000u | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
		}
	}
	s->height = lines;
}

static int audioRead(struct Slot* s, int discard) {
	int n = AUDIO_RATE / (s->pal ? 50 : 60);
	snes_setSamples(snes(s), s->audio, n);
	return discard ? 0 : n;
}

static int saveRead(struct Slot* s) {
	int size = snes_saveBattery(snes(s), NULL);
	if (size <= 0) return 0;
	uint8_t* out = malloc(size);
	snes_saveBattery(snes(s), out);
	s->blob = out; s->blobSize = size; s->blobOwned = true;
	return size;
}

static int saveWrite(struct Slot* s, const uint8_t* data, size_t size) {
	return snes_loadBattery(snes(s), (uint8_t*) data, (int) size) ? 1 : 0;
}

static int stateSave(struct Slot* s) {
	int size = snes_saveState(snes(s), NULL);
	if (size <= 0) return 0;
	uint8_t* out = malloc(size);
	snes_saveState(snes(s), out);
	s->blob = out; s->blobSize = size; s->blobOwned = true;
	return size;
}

static int stateLoad(struct Slot* s, const uint8_t* data, size_t size) {
	return snes_loadState(snes(s), (uint8_t*) data, (int) size) ? 1 : 0;
}

static void cheatsClear(struct Slot* s) {
	struct Game* g = game(s);
	Cart* c = g->snes->cart;
	for (int i = g->count - 1; i >= 0; i--) if (g->cheats[i].rom) c->rom[g->cheats[i].offset] = g->cheats[i].old;
	g->count = 0;
}

static int hex(char ch) {
	if (ch >= '0' && ch <= '9') return ch - '0';
	if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
	if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
	return -1;
}

/* Reads "AAAAAAVV" or "AAAAAA:VV" (an address and a byte) or the dashed "XXXX-XXXX" form, which is
 * the same thing with the digits substituted and the address bits shuffled. */
static bool parse(const char* line, uint32_t* adr, uint8_t* val) {
	char d[9]; int n = 0; bool dashed = false;
	for (const char* p = line; *p; p++) {
		if (*p == '-') { dashed = true; continue; }
		if (*p == ':' || *p == ' ') continue;
		if (hex(*p) < 0 || n >= 8) return false;
		d[n++] = *p;
	}
	if (n != 8) return false;
	uint32_t v = 0;
	if (!dashed) {
		for (int i = 0; i < 8; i++) v = (v << 4) | hex(d[i]);
		*adr = v >> 8; *val = v & 0xff;
		return true;
	}
	static const char digits[] = "DF4709156BC8A23E";
	for (int i = 0; i < 8; i++) {
		const char* at = strchr(digits, d[i] >= 'a' ? d[i] - 32 : d[i]);
		if (!at) return false;
		v = (v << 4) | (uint32_t) (at - digits);
	}
	*val = v >> 24;
	static const char order[] = "ijklqrstopabcduvwxefghmn";
	uint32_t a = 0;
	for (int p = 0; p < 24; p++) if (v & (1u << (23 - p))) a |= 1u << (23 - (order[p] - 'a'));
	*adr = a;
	return true;
}

static int cheatAdd(struct Slot* s, const char* line) {
	struct Game* g = game(s);
	struct Cheat c = { 0 };
	if (g->count >= MAX_CHEATS || !parse(line, &c.adr, &c.val)) return 0;
	uint8_t bank = c.adr >> 16; uint16_t adr = c.adr & 0xffff;
	Cart* cart = g->snes->cart;
	if (bank == 0x7e || bank == 0x7f) {
		c.adr = ((bank & 1) << 16) | adr;
	} else if ((bank & 0x7f) < 0x40 && adr < 0x2000) {
		c.adr = adr; /* the low mirror of work memory */
	} else if (adr >= 0x8000 || (bank & 0x7f) >= 0x40) {
		c.rom = true;
		c.offset = (cart->type == 1 || cart->type == 4 ? (uint32_t) ((bank & 0x7f) << 15) | (adr & 0x7fff) : (uint32_t) ((bank & 0x3f) << 16) | adr) & (cart->romSize - 1);
		c.old = cart->rom[c.offset];
		cart->rom[c.offset] = c.val;
	} else {
		return 0;
	}
	g->cheats[g->count++] = c;
	return 1;
}

const struct Backend tp_snes = { load, unload, reset, setKeys, runFrame, audioRead, saveRead, saveWrite, stateSave, stateLoad, cheatsClear, cheatAdd };
