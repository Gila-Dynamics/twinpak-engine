/* Twinpak engine glue: a small C API over libmgba (https://mgba.io, MPL 2.0) and the
 * other engines (twinpak_snes.c, twinpak_nes.c), compiled to
 * single-threaded WebAssembly. Up to two cores live in one module so dual play needs no second
 * WebAssembly instance. This file is Twinpak's own code; mGBA itself is used unmodified. */
#include <emscripten.h>
#include <stdlib.h>
#include <string.h>

#include <mgba-util/audio-buffer.h>
#include <mgba-util/audio-resampler.h>
#include <mgba/core/cheats.h>
#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/serialize.h>
#include <mgba-util/vfs.h>

#include "twinpak.h"

static struct Slot slots[SLOTS];

static void _log(struct mLogger* logger, int category, enum mLogLevel level, const char* format, va_list args) {
	UNUSED(logger); UNUSED(category); UNUSED(level); UNUSED(format); UNUSED(args);
}
static struct mLogger nullLogger = { .log = _log };

static struct Slot* slot(int i) { return (i >= 0 && i < SLOTS) ? &slots[i] : NULL; }

void tp_drop_blob(struct Slot* s) {
	if (s->blob && s->blobOwned) free(s->blob);
	s->blob = NULL; s->blobSize = 0; s->blobOwned = false;
}

/* mGBA makes sound at the game's own rate; this turns it into AUDIO_RATE for the app. */
struct Mix { bool on; double rate; struct mAudioBuffer out; struct mAudioResampler resampler; };
static struct Mix mix[SLOTS];

static void mixStop(int i) {
	if (!mix[i].on) return;
	mAudioResamplerDeinit(&mix[i].resampler);
	mAudioBufferDeinit(&mix[i].out);
	mix[i].on = false;
}

static void mixStart(int i, struct mCore* core) {
	mixStop(i);
	struct Mix* m = &mix[i];
	m->rate = core->audioSampleRate(core);
	mAudioBufferInit(&m->out, AUDIO_CAP, 2);
	mAudioResamplerInit(&m->resampler, mINTERPOLATOR_SINC);
	mAudioResamplerSetSource(&m->resampler, core->getAudioBuffer(core), m->rate, true);
	mAudioResamplerSetDestination(&m->resampler, &m->out, AUDIO_RATE);
	m->on = true;
}

EMSCRIPTEN_KEEPALIVE void tp_unload(int i) {
	struct Slot* s = slot(i);
	if (!s) return;
	if (s->other) {
		tp_drop_blob(s);
		s->other->unload(s);
		s->other = NULL; s->impl = NULL;
		free(s->video); s->video = NULL;
		free(s->audio); s->audio = NULL;
		return;
	}
	if (!s->core) return;
	tp_drop_blob(s);
	mCoreConfigDeinit(&s->core->config);
	s->core->deinit(s->core);
	s->core = NULL;
	free(s->video); s->video = NULL;
	free(s->audio); s->audio = NULL;
}

/* Loads a game for the given system (0 = GBA, 1 = GB/GBC, 2 = NES, 3 = SNES; the app works it out
 * from the file). Returns the system, or -1 on failure. The ROM bytes are copied, so the caller may free its buffer. */
EMSCRIPTEN_KEEPALIVE int tp_load(int i, const uint8_t* rom, size_t size, int system) {
	struct Slot* s = slot(i);
	if (!s) return -1;
	tp_unload(i);
	if (system >= 2) {
		const struct Backend* be = system == 2 ? &tp_nes : system == 3 ? &tp_snes : NULL;
		if (!be) return -1;
		s->video = calloc(MAX_W * MAX_H, sizeof(uint32_t));
		s->audio = malloc(AUDIO_CAP * 2 * sizeof(int16_t));
		s->width = 256; s->height = 224;
		if (!be->load(s, rom, size)) {
			free(s->video); s->video = NULL;
			free(s->audio); s->audio = NULL;
			s->impl = NULL;
			return -1;
		}
		s->other = be;
		return system;
	}
	mLogSetDefaultLogger(&nullLogger);

	struct VFile* vf = VFileMemChunk(rom, size);
	if (!vf) return -1;
	struct mCore* core = mCoreCreate(system == 0 ? mPLATFORM_GBA : mPLATFORM_GB);
	if (!core) { vf->close(vf); return -1; }
	if (!core->init(core)) { vf->close(vf); return -1; }
	mCoreInitConfig(core, NULL);
	mCoreConfigSetIntValue(&core->config, "skipBios", 1);
	/* Master volume is 0 unless set (0x100 = full). The shipped build predates this line, so
	 * src/app/engine/session.ts also sets it through tp_set_option. */
	mCoreConfigSetIntValue(&core->config, "volume", 0x100);
	mCoreConfigSetIntValue(&core->config, "mute", 0);
	mCoreConfigSetValue(&core->config, "idleOptimization", "remove");
	mCoreLoadConfig(core);

	s->video = malloc(MAX_W * MAX_H * sizeof(uint32_t));
	s->audio = malloc(AUDIO_CAP * 2 * sizeof(int16_t));
	core->setVideoBuffer(core, (mColor*) s->video, MAX_W);
	core->setAudioBufferSize(core, 4096);

	if (!core->loadROM(core, vf)) {
		vf->close(vf);
		mCoreConfigDeinit(&core->config);
		core->deinit(core);
		free(s->video); s->video = NULL;
		free(s->audio); s->audio = NULL;
		return -1;
	}
	s->core = core;
	core->currentVideoSize(core, &s->width, &s->height);
	core->reset(core);
	mixStart(i, core);
	core->currentVideoSize(core, &s->width, &s->height);
	return core->platform(core) == mPLATFORM_GBA ? 0 : 1;
}

EMSCRIPTEN_KEEPALIVE void tp_reset(int i) {
	struct Slot* s = slot(i);
	if (s && s->other) { s->other->reset(s); return; }
	if (s && s->core) s->core->reset(s->core);
}

EMSCRIPTEN_KEEPALIVE void tp_set_keys(int i, uint32_t keys) {
	struct Slot* s = slot(i);
	if (s && s->other) { s->other->setKeys(s, keys); return; }
	if (s && s->core) s->core->setKeys(s->core, keys);
}

EMSCRIPTEN_KEEPALIVE void tp_run_frame(int i) {
	struct Slot* s = slot(i);
	if (s && s->other) { s->other->runFrame(s); return; }
	if (!s || !s->core) return;
	s->core->runFrame(s->core);
	s->core->currentVideoSize(s->core, &s->width, &s->height);
}

EMSCRIPTEN_KEEPALIVE uint32_t* tp_video(int i) { struct Slot* s = slot(i); return s ? s->video : NULL; }
EMSCRIPTEN_KEEPALIVE int tp_video_stride(void) { return MAX_W; }
EMSCRIPTEN_KEEPALIVE int tp_width(int i) { struct Slot* s = slot(i); return s ? (int) s->width : 0; }
EMSCRIPTEN_KEEPALIVE int tp_height(int i) { struct Slot* s = slot(i); return s ? (int) s->height : 0; }
EMSCRIPTEN_KEEPALIVE int16_t* tp_audio(int i) { struct Slot* s = slot(i); return s ? s->audio : NULL; }
EMSCRIPTEN_KEEPALIVE int tp_audio_rate(void) { return AUDIO_RATE; }

/* Moves the audio made since the last call into the slot's buffer (interleaved stereo int16);
 * returns the number of stereo frames. With discard set the audio is dropped (fast-forward, mute). */
EMSCRIPTEN_KEEPALIVE int tp_audio_read(int i, int discard) {
	struct Slot* s = slot(i);
	if (s && s->other) { return s->other->audioRead(s, discard); }
	if (!s || !s->core) return 0;
	struct Mix* m = &mix[i];
	if (!m->on) return 0;
	/* A game can change the rate it makes sound at while it runs. */
	double rate = s->core->audioSampleRate(s->core);
	if (rate != m->rate) { m->rate = rate; mAudioResamplerSetSource(&m->resampler, s->core->getAudioBuffer(s->core), rate, true); }
	mAudioResamplerProcess(&m->resampler);
	int n = (int) mAudioBufferRead(&m->out, s->audio, AUDIO_CAP);
	return discard ? 0 : n;
}

EMSCRIPTEN_KEEPALIVE uint8_t* tp_blob(int i) { struct Slot* s = slot(i); return s ? s->blob : NULL; }

/* Battery save (what the cartridge would keep). Returns its size; read it at tp_blob(). */
EMSCRIPTEN_KEEPALIVE int tp_save_read(int i) {
	struct Slot* s = slot(i);
	if (s && s->other) { tp_drop_blob(s); return s->other->saveRead(s); }
	if (!s || !s->core) return 0;
	tp_drop_blob(s);
	void* sram = NULL;
	size_t size = s->core->savedataClone(s->core, &sram);
	if (!size || !sram) return 0;
	s->blob = sram; s->blobSize = size; s->blobOwned = true;
	return (int) size;
}

EMSCRIPTEN_KEEPALIVE int tp_save_write(int i, const uint8_t* data, size_t size) {
	struct Slot* s = slot(i);
	if (s && s->other) { return s->other->saveWrite(s, data, size); }
	if (!s || !s->core) return 0;
	return s->core->savedataRestore(s->core, data, size, true) ? 1 : 0;
}

/* Save state. Returns its size; read it at tp_blob(). */
EMSCRIPTEN_KEEPALIVE int tp_state_save(int i) {
	struct Slot* s = slot(i);
	if (s && s->other) { tp_drop_blob(s); return s->other->stateSave(s); }
	if (!s || !s->core) return 0;
	tp_drop_blob(s);
	struct VFile* vf = VFileMemChunk(NULL, 0);
	if (!mCoreSaveStateNamed(s->core, vf, SAVESTATE_SAVEDATA | SAVESTATE_RTC)) { vf->close(vf); return 0; }
	size_t size = vf->size(vf);
	void* out = malloc(size);
	vf->seek(vf, 0, SEEK_SET);
	vf->read(vf, out, size);
	vf->close(vf);
	s->blob = out; s->blobSize = size; s->blobOwned = true;
	return (int) size;
}

EMSCRIPTEN_KEEPALIVE int tp_state_load(int i, const uint8_t* data, size_t size) {
	struct Slot* s = slot(i);
	if (s && s->other) { return s->other->stateLoad(s, data, size); }
	if (!s || !s->core) return 0;
	struct VFile* vf = VFileFromConstMemory(data, size);
	bool ok = mCoreLoadStateNamed(s->core, vf, SAVESTATE_RTC);
	vf->close(vf);
	return ok ? 1 : 0;
}

/* Engine options by mGBA config name (for example "gb.pal[0]", "gb.model", "sgb.borders"). */
EMSCRIPTEN_KEEPALIVE void tp_set_option(int i, const char* key, const char* value) {
	struct Slot* s = slot(i);
	if (s && s->other) { return; }
	if (!s || !s->core) return;
	mCoreConfigSetValue(&s->core->config, key, value);
	s->core->loadConfig(s->core, &s->core->config);
	s->core->reloadConfigOption(s->core, key, NULL);
}

EMSCRIPTEN_KEEPALIVE void tp_cheats_clear(int i) {
	struct Slot* s = slot(i);
	if (s && s->other) { s->other->cheatsClear(s); return; }
	if (!s || !s->core) return;
	struct mCheatDevice* device = s->core->cheatDevice(s->core);
	if (device) mCheatDeviceClear(device);
}

/* Adds one named cheat; `code` may hold several lines. Returns 1 when every line parsed. */
EMSCRIPTEN_KEEPALIVE int tp_cheat_add(int i, const char* name, const char* code) {
	struct Slot* s = slot(i);
	if (s && s->other) {
		int ok = 1;
		char* copy = strdup(code);
		char* save = NULL;
		for (char* line = strtok_r(copy, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
			if (*line && !s->other->cheatAdd(s, line)) ok = 0;
		}
		free(copy);
		return ok;
	}
	if (!s || !s->core) return 0;
	struct mCheatDevice* device = s->core->cheatDevice(s->core);
	if (!device) return 0;
	struct mCheatSet* set = device->createSet(device, name);
	if (!set) return 0;
	mCheatAddSet(device, set);
	set->enabled = true;
	int ok = 1;
	char* copy = strdup(code);
	char* save = NULL;
	for (char* line = strtok_r(copy, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
		if (!*line) continue;
		if (!mCheatAddLine(set, line, 0)) ok = 0;
	}
	free(copy);
	mCheatRefresh(device, set);
	return ok;
}

EMSCRIPTEN_KEEPALIVE const char* tp_engine_version(void) { return "mGBA " MGBA_TAG; }

/* Tells the engine whether the app will show the next frames. Engines that can save work by not
 * drawing do so (the game itself still runs every frame). */
EMSCRIPTEN_KEEPALIVE void tp_set_draw(int i, int on) { struct Slot* s = slot(i); if (s) s->skipDraw = !on; }

/* 1 when the game was made for 50 Hz television (the app then paces it at 50 frames a second). */
EMSCRIPTEN_KEEPALIVE int tp_is_pal(int i) { struct Slot* s = slot(i); return s && s->other ? s->pal : 0; }
