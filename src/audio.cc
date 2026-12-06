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

// audio.hh's implementation: load the WAV bank, play through the SDL3
// stream. No GL, no Engine knowledge (see audio.hh for the contract).

#include "audio.hh"

#include <algorithm> // std::clamp
#include <filesystem>
#include <vector>

// The source-tree assets/sounds/ directory, baked in by CMake (absolute
// path on the build machine). Same pattern as DEMO_SHADERS_DIR in
// shaders.cc: candidate 2 lets the binary run from the build tree without
// the files being copied next to it; an empty value skips candidate 2.
#ifndef DEMO_SOUNDS_DIR
#define DEMO_SOUNDS_DIR ""
#endif

namespace {

// The file name for a sound: the enum's name lowercased + ".wav" (the
// enum values are Pickup/Win; the files are pickup.wav/win.wav). Kept as
// a table rather than a transform so the names are visible in one place.
const char *sound_file_name(Sound sound) {
    switch (sound) {
    case Sound::Pickup:
        return "pickup.wav";
    case Sound::Win:
        return "win.wav";
    }
    return nullptr; // unreachable: every enum value is listed above
}

// The candidate sounds/ directories, in resolution order (mirrors
// shaders.cc's candidate_dirs()): next to the executable first (the
// portable-install case), then the source tree. SDL_GetBasePath() returns
// a pointer to SDL's internal cache (SDL_filesystem.c): valid for the
// process lifetime, never freed by the caller.
std::vector<std::filesystem::path> candidate_dirs() {
    std::vector<std::filesystem::path> dirs;
    if (const char *base = SDL_GetBasePath()) {
        std::filesystem::path dir(base);
        dirs.push_back(dir / "assets" / "sounds");
    }
    if (DEMO_SOUNDS_DIR[0] != '\0') {
        std::filesystem::path dir(DEMO_SOUNDS_DIR);
        dirs.push_back(dir);
    }
    return dirs;
}

} // namespace

std::string Audio::resolve_path(Sound sound) const {
    // The first candidate that exists wins. Unlike the shaders (a missing
    // shader is fatal), a missing sound degrades gracefully — but the
    // resolution itself is shared so both layers resolve the same way.
    const char *name = sound_file_name(sound);
    for (const std::filesystem::path &dir : candidate_dirs()) {
        std::filesystem::path path = dir / name;
        if (std::filesystem::exists(path)) {
            return path.string();
        }
    }
    return std::string(); // not found: play() degrades, init() warns
}

void Audio::init() {
    // Open the default playback device as a stream. SDL picks the device
    // format and converts everything we put into it (resampling, channel
    // count, sample format), so the WAVs can be any sane PCM.
    this->stream_ =
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr,
                                  nullptr, nullptr);
    if (this->stream_ == nullptr) {
        // Degrade, do not throw: a machine with no audio device (or a
        // headless session) still runs the demo and the selftest — they
        // just run silent. The reason goes to the console and the GUI.
        this->last_error_ = std::string("Audio: no playback device (") +
                            SDL_GetError() + ") — running silent.";
        std::cerr << this->last_error_ << "\n";
        return;
    }

    // The device SDL just opened starts *paused* (verified against
    // SDL3: SDL_AudioDevicePaused() reports 1 after the open). Data put
    // into the stream queues forever and nothing is heard — the fix is
    // one resume call. Without it the whole layer is silent on every
    // machine (this was the Phase 5 PoC's first bug, caught on real
    // hardware).
    if (!SDL_ResumeAudioStreamDevice(this->stream_)) {
        this->last_error_ =
            std::string("Audio: could not resume the playback device (") +
            SDL_GetError() + ") — running silent.";
        std::cerr << this->last_error_ << "\n";
        SDL_DestroyAudioStream(this->stream_);
        this->stream_ = nullptr;
        return;
    }

    // Load every sound's WAV into memory (the shared loop — see
    // load_all_sounds()). A missing or corrupt file degrades that one
    // sound; the rest still work.
    this->load_all_sounds();

    if (!this->any_sound_loaded()) {
        // No sounds at all: the device is open but there is nothing to
        // play. Report it (the GUI's status line shows last_error()), but
        // stay "ready" in the sense that the device works — a later-added
        // sound file would be picked up by a restart.
        this->last_error_ = "Audio: no sound files loaded — running silent.";
        std::cerr << this->last_error_ << "\n";
        return;
    }

    this->ready_ = true;
    std::cout << "Audio initialized (stream open, "
              << "sounds loaded).\n";
}

void Audio::load_all_sounds() {
    // Load every sound's WAV into memory. A missing or corrupt file
    // degrades that one sound (play() on it is a no-op); the rest still
    // work. SDL_LoadWAV allocates with SDL_malloc, so the buffers are
    // freed with SDL_free in the destructor.
    for (int i = 0; i <= static_cast<int>(Sound::Win); ++i) {
        LoadedSound &slot = this->sounds_[i];
        const std::string path =
            this->resolve_path(static_cast<Sound>(i));
        if (path.empty()) {
            std::cerr << "Audio: sound file not found for sound " << i
                      << " (tried assets/sounds/ next to the executable and "
                      << "the source tree)\n";
            continue;
        }
        if (!SDL_LoadWAV(path.c_str(), &slot.spec, &slot.data, &slot.length)) {
            std::cerr << "Audio: could not load '" << path << "': "
                      << SDL_GetError() << "\n";
            continue;
        }
        slot.loaded = true;
    }
}

bool Audio::any_sound_loaded() const {
    for (const LoadedSound &slot : this->sounds_) {
        if (slot.loaded) {
            return true;
        }
    }
    return false;
}

void Audio::note_reload_failure(const std::string &reason) {
    // Accumulate the reasons (a reload can fail on several sounds at
    // once); the GUI shows the whole string.
    if (!this->last_reload_error_.empty()) {
        this->last_reload_error_ += "; ";
    }
    this->last_reload_error_ += "Audio: " + reason;
    std::cerr << this->last_reload_error_ << "\n";
}

void Audio::reload_sounds() {
    // Re-read every sound's WAV and hot-swap the bank. A sound whose file
    // is missing or corrupt keeps its previous buffer (a bad edit never
    // silences a working sound) and is named in last_reload_error(); the
    // rest swap in. The reload is all-or-nothing per sound, never across
    // the bank: each slot is replaced only when its own file loaded.
    this->last_reload_error_.clear();
    for (int i = 0; i <= static_cast<int>(Sound::Win); ++i) {
        Sound sound = static_cast<Sound>(i);
        const std::string path = this->resolve_path(sound);
        if (path.empty()) {
            this->note_reload_failure("sound file not found for sound " +
                                      std::to_string(i));
            continue;
        }
        SDL_AudioSpec spec{};
        Uint8 *data = nullptr;
        Uint32 length = 0;
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &length)) {
            this->note_reload_failure("could not load '" + path + "': " +
                                      SDL_GetError());
            continue;
        }
        // The new buffer loaded: free the old one and swap. (SDL_LoadWAV
        // allocates with SDL_malloc, so SDL_free releases it.)
        LoadedSound &slot = this->sounds_[i];
        if (slot.data != nullptr) {
            SDL_free(slot.data);
        }
        slot.data = data;
        slot.length = length;
        slot.spec = spec;
        slot.loaded = true;
    }
}

Audio::~Audio() {
    // Destroy the stream first (it owns the device binding), then free
    // the loaded buffers. Both are null/flag-checked, so this is safe
    // after a failed init() and safe to call twice.
    if (this->stream_ != nullptr) {
        SDL_DestroyAudioStream(this->stream_);
        this->stream_ = nullptr;
    }
    for (LoadedSound &slot : this->sounds_) {
        if (slot.data != nullptr) {
            SDL_free(slot.data);
            slot.data = nullptr;
            slot.loaded = false;
        }
    }
}

void Audio::play(Sound sound) {
    // Silent no-op when degraded (no device) or when this sound's file
    // failed to load. The volume is applied here by scaling the PCM into
    // a scratch buffer — the loaded data stays untouched, so the next
    // play() uses the current volume.
    if (this->stream_ == nullptr) {
        return;
    }
    LoadedSound &slot = this->sounds_[static_cast<int>(sound)];
    if (!slot.loaded) {
        return;
    }

    if (this->volume >= 1.0f) {
        // Full volume: queue the loaded bytes as-is (the common case).
        SDL_PutAudioStreamData(this->stream_, slot.data,
                               static_cast<int>(slot.length));
        return;
    }
    if (this->volume <= 0.0f) {
        return; // muted: drop the sound entirely
    }

    // Scale the PCM by the volume. The samples are 16-bit signed (the
    // generated WAVs are; SDL_LoadWAV reports the format, and a non-16-bit
    // file would be converted by the stream anyway — but the scaling here
    // assumes the loaded format, so it checks). SDL_AUDIO_S16 is the
    // native-endian 16-bit format (S16LE on little-endian machines).
    if (slot.spec.format != SDL_AUDIO_S16) {
        // Not the expected format: play unscaled rather than corrupt the
        // samples. (The PoC's files are all S16; this is a guard, not a
        // feature.)
        SDL_PutAudioStreamData(this->stream_, slot.data,
                               static_cast<int>(slot.length));
        return;
    }
    std::vector<Sint16> scaled(slot.length / sizeof(Sint16));
    const Sint16 *source = reinterpret_cast<const Sint16 *>(slot.data);
    for (size_t i = 0; i < scaled.size(); ++i) {
        scaled[i] = static_cast<Sint16>(
            std::clamp(static_cast<float>(source[i]) * this->volume,
                       -32768.0f, 32767.0f));
    }
    SDL_PutAudioStreamData(this->stream_, scaled.data(),
                           static_cast<int>(scaled.size() * sizeof(Sint16)));
}

void Audio::set_volume(float value) {
    this->volume = std::clamp(value, 0.0f, 1.0f);
}