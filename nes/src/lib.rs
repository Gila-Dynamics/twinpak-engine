//! C-callable wrapper around tetanes-core for the Twinpak engine (see ../twinpak_nes.c).
//! Twinpak's own code, MPL 2.0. tetanes-core is MIT OR Apache-2.0.
use std::{ffi::{CStr, c_char}, ptr, slice};

use tetanes_core::{input::JoypadBtn, prelude::*, video::VideoFilter};

pub struct Nes {
    deck: ControlDeck,
    blob: Vec<u8>,
}

fn deck<'a>(n: *mut Nes) -> &'a mut Nes {
    unsafe { &mut *n }
}

/// Loads a game. Returns null when the file is not a game this engine can run.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_new(rom: *const u8, len: usize, rate: f32) -> *mut Nes {
    let mut cfg = Config::default().with_sram_dir(None);
    cfg.filter = VideoFilter::Pixellate;
    cfg.region = NesRegion::Auto;
    let mut deck = ControlDeck::with_config(cfg);
    deck.set_sample_rate(rate);
    let mut bytes = unsafe { slice::from_raw_parts(rom, len) };
    if deck.load_rom("game", &mut bytes).is_err() {
        return ptr::null_mut();
    }
    Box::into_raw(Box::new(Nes { deck, blob: Vec::new() }))
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_free(n: *mut Nes) {
    if !n.is_null() {
        drop(unsafe { Box::from_raw(n) });
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_reset(n: *mut Nes) {
    deck(n).deck.reset(ResetKind::Soft);
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_is_pal(n: *mut Nes) -> i32 {
    matches!(deck(n).deck.region(), NesRegion::Pal | NesRegion::Dendy) as i32
}

/// Buttons as bits: A B Select Start Up Down Left Right.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_keys(n: *mut Nes, keys: u32) {
    const ORDER: [JoypadBtn; 8] = [
        JoypadBtn::A, JoypadBtn::B, JoypadBtn::Select, JoypadBtn::Start,
        JoypadBtn::Up, JoypadBtn::Down, JoypadBtn::Left, JoypadBtn::Right,
    ];
    let pad = deck(n).deck.joypad_mut(Player::One);
    for (i, b) in ORDER.iter().enumerate() {
        pad.set_button(*b, keys & (1 << i) != 0);
    }
}

/// Runs one frame and writes the picture (256 x 240, four bytes a dot: R G B A) to `video`.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_frame(n: *mut Nes, video: *mut u8) {
    let n = deck(n);
    let _ = n.deck.clock_frame();
    let frame = n.deck.frame_buffer();
    unsafe { ptr::copy_nonoverlapping(frame.as_ptr(), video, frame.len()) };
}

/// Copies the sound made by the last frame (one channel) into `out` as stereo; returns the frame count.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_audio(n: *mut Nes, out: *mut i16, cap: usize) -> usize {
    let samples = deck(n).deck.audio_samples();
    let count = samples.len().min(cap);
    let out = unsafe { slice::from_raw_parts_mut(out, count * 2) };
    for (i, s) in samples.iter().take(count).enumerate() {
        let v = (s.clamp(-1.0, 1.0) * 32767.0) as i16;
        out[i * 2] = v;
        out[i * 2 + 1] = v;
    }
    count
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_blob(n: *mut Nes) -> *const u8 {
    deck(n).blob.as_ptr()
}

/// Battery memory into the blob; returns its size (0 when the game keeps none).
#[unsafe(no_mangle)]
pub extern "C" fn tpn_save_read(n: *mut Nes) -> usize {
    let n = deck(n);
    n.blob.clear();
    if n.deck.cart_battery_backed() == Some(true) {
        let sram = n.deck.sram().to_vec();
        n.blob = sram;
    }
    n.blob.len()
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_save_write(n: *mut Nes, data: *const u8, len: usize) -> i32 {
    let n = deck(n);
    if n.deck.cart_battery_backed() != Some(true) || n.deck.sram().len() != len {
        return 0;
    }
    n.deck.set_sram(unsafe { slice::from_raw_parts(data, len) });
    1
}

/// A save state into the blob; returns its size.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_state_save(n: *mut Nes) -> usize {
    let n = deck(n);
    n.blob.clear();
    if n.deck.serialize_state(&mut n.blob).is_err() {
        n.blob.clear();
    }
    n.blob.len()
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_state_load(n: *mut Nes, data: *const u8, len: usize) -> i32 {
    deck(n).deck.deserialize_state(unsafe { slice::from_raw_parts(data, len) }).is_ok() as i32
}

#[unsafe(no_mangle)]
pub extern "C" fn tpn_cheats_clear(n: *mut Nes) {
    deck(n).deck.clear_genie_codes();
}

/// Adds one Game Genie code (six or eight letters). Returns 1 when it is a valid code.
#[unsafe(no_mangle)]
pub extern "C" fn tpn_cheat_add(n: *mut Nes, code: *const c_char) -> i32 {
    let Ok(code) = unsafe { CStr::from_ptr(code) }.to_str() else { return 0 };
    deck(n).deck.add_genie_code(code.trim().to_uppercase()).is_ok() as i32
}
