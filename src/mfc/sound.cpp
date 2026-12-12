// PlaySound on SDL_mixer: one sound at a time, a new one replaces the old.
#include "mfc.h"
#include "shim_internal.h"

#include <SDL.h>
#include <SDL_mixer.h>
#include <map>
#include <string>

static bool g_audio;
static std::map<std::string, Mix_Chunk *> g_cache;

void shim_InitSound() {
    if (getenv("DECKER_NOSOUND")) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0) {
        fprintf(stderr, "decker: no audio: %s\n", Mix_GetError());
        return;
    }
    Mix_AllocateChannels(1);
    g_audio = true;
}

void shim_ShutdownSound() {
    if (!g_audio) return;
    Mix_HaltChannel(-1);
    for (auto &c : g_cache) Mix_FreeChunk(c.second);
    g_cache.clear();
    Mix_CloseAudio();
    g_audio = false;
}

BOOL PlaySound(LPCTSTR sound, HMODULE, DWORD flags) {
    if (!g_audio) return FALSE;
    if (!sound || (flags & SND_PURGE)) {
        Mix_HaltChannel(-1);
        return TRUE;
    }
    if ((flags & SND_NOSTOP) && Mix_Playing(0)) return FALSE;
    std::string path = (const char *)shim::ResolvePath(sound);
    auto it = g_cache.find(path);
    Mix_Chunk *c;
    if (it != g_cache.end()) c = it->second;
    else {
        c = Mix_LoadWAV(path.c_str());
        if (!c) return FALSE;
        g_cache[path] = c;
    }
    Mix_PlayChannel(0, c, (flags & SND_LOOP) ? -1 : 0);
    if (!(flags & SND_ASYNC)) {
        while (Mix_Playing(0)) SDL_Delay(10);
    }
    return TRUE;
}

BOOL sndPlaySound(LPCTSTR sound, UINT flags) { return PlaySound(sound, nullptr, flags | SND_FILENAME); }

// Low word: left channel, high word: right; 0xFFFF is full volume.
MMRESULT waveOutSetVolume(HWAVEOUT, DWORD volume) {
    int left = volume & 0xFFFF, right = volume >> 16;
    int level = (left + right) / 2 * MIX_MAX_VOLUME / 0xFFFF;
    if (g_audio) Mix_Volume(-1, level);
    return 0;
}
