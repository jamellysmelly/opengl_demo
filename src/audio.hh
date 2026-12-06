/*
 * Copyright (C) 2022-2026 Jamal Royce Smith <smellyjamelly@shaw.ca>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "includes.hh"

// The audio layer (Phase 5): WAV sound effects played through SDL3's audio
// stream API. A PoC of the seam — two small committed WAV files under
// assets/sounds/, loaded with SDL_LoadWAV() (which ships inside the pinned
// SDL3, so no new dependency), mixed by the output device via
// SDL_PutAudioStreamData().
//
// Layering like Input/Game: no GL, no Engine knowledge. The Engine owns
// one Audio; it is initialized at Engine construction (init() degrades
// gracefully — a machine with no audio device logs a warning and play()
// becomes a no-op, so the demo and the selftest run everywhere), and
// destroyed before the Platform (the stream needs SDL alive — same rule as
// every other SDL-touching member).
//
// The volume is a master gain applied at playback time (scaled into the
// PCM before it is queued), so the GUI's slider needs no device-level
// state and muting is just 0.0.

// The sound effects the demo can play. Each names one WAV file under
// assets/sounds/ (the file name is the enum's lowercase name + ".wav").
enum class Sound {
    Pickup, // the game's collectible pickup blip
    Win,    // the game's win arpeggio
};

class Audio {
  public:
    // The master volume, 0.0 (mute) .. 1.0 (full). Owned by the GUI's
    // slider; applied at playback time. Clamped to 0..1 by set_volume().
    float volume = 1.0f;

    // Re-reads every sound's WAV from disk and hot-swaps the bank
    // (asset hot-reload). A sound whose file is missing or corrupt keeps
    // its previous buffer (a bad edit never silences a working sound);
    // the result is reported through last_reload_error() (empty when
    // every sound reloaded). Never throws. Safe to call before init()
    // (the bank is simply reloaded when it exists).
    void reload_sounds();

    // The reason the last reload_sounds() call reported a problem (empty
    // when every sound reloaded or it was never called). For the GUI's
    // status line.
    const std::string &last_reload_error() const {
        return this->last_reload_error_;
    }

    // Default-constructs (no SDL touched). The Engine constructor calls
    // init() once SDL is up.
    Audio() = default;

    // Initializes the audio subsystem: opens the default playback device
    // as a stream and loads every sound's WAV into memory. Never throws —
    // a failure (no device, missing file) is reported through
    // last_error() and leaves the Audio in a degraded state where play()
    // is a silent no-op and the GUI can show why. Throws only on
    // std::bad_alloc-class failures from the standard library itself.
    void init();

    // Tears down: destroys the stream and frees the loaded buffers. Safe
    // to call multiple times and after a failed init().
    ~Audio();

    // Audio holds SDL resources that must not be shared or copied.
    Audio(const Audio &) = delete;
    Audio &operator=(const Audio &) = delete;

    // Plays a sound (queues its PCM into the output stream; non-blocking —
    // the stream mixes it with everything else). A no-op when init()
    // degraded (no device) or the sound's file failed to load. The volume
    // is applied here, so changing it affects the next play() only.
    void play(Sound sound);

    // Sets the master volume, clamped to 0.0..1.0.
    void set_volume(float value);

    // True when init() succeeded and sound can actually be heard (device
    // open + at least one sound loaded). The GUI shows this as the audio
    // status.
    bool ready() const { return this->ready_; }

    // The reason init() degraded (empty when ready()). For the GUI's
    // status line and the console warning.
    const std::string &last_error() const { return this->last_error_; }

  private:
    // One loaded sound: the PCM bytes (owned, SDL-allocated) and the
    // format they were loaded as (the stream converts to the device's
    // format on put, so the files can be any sane WAV).
    struct LoadedSound {
        Uint8 *data = nullptr;
        Uint32 length = 0;
        SDL_AudioSpec spec{};
        bool loaded = false;
    };

    // The path resolution for the WAV files: <exe-dir>/assets/sounds/
    // first (the installed layout — CMake copies them next to the binary,
    // like shaders/), then DEMO_SOUNDS_DIR baked by CMake (the build-tree
    // layout). Mirrors shaders.hh's resolution; the .cc holds the
    // details.
    std::string resolve_path(Sound sound) const;

    // Loads every sound's WAV into the bank (the init() loop, extracted
    // so reload_sounds() can share the resolution and the degradation
    // policy). A missing or corrupt file degrades that one sound.
    void load_all_sounds();

    // True when at least one sound in the bank loaded (init()'s
    // "anything to play?" check).
    bool any_sound_loaded() const;

    // Records one reload failure reason (accumulated into
    // last_reload_error_, printed to stderr). Shared by reload_sounds()
    // so every failure path reports the same way.
    void note_reload_failure(const std::string &reason);

    // The loaded bank, one entry per Sound value.
    LoadedSound sounds_[static_cast<int>(Sound::Win) + 1] = {};

    // The output stream (default playback device), or null when degraded.
    SDL_AudioStream *stream_ = nullptr;

    // True when init() fully succeeded (device open; sound loading is
    // per-sound — a missing file degrades that sound, not the whole
    // layer).
    bool ready_ = false;

    // Why init() degraded (empty when ready()).
    std::string last_error_;

    // The problem the last reload_sounds() call reported (empty when every
    // sound reloaded; see the public accessor).
    std::string last_reload_error_;
};
