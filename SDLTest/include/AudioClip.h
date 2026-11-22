#pragma once
#include "AResource.h"
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <string>

// ---------------------------------------------------------------------------
// AudioClip: one loaded sound (wav, ogg, ...), a resource of AudioManager. Wraps a
// MIX_Audio, which is reference-counted by SDL_mixer, so a track that is still
// playing it stays valid.
//   loadData() : opens and decodes the file: a short clip fully (cheap to mix,
//                many at once), a long one (music) is streamed from the file.
//                WORKER-SAFE: MIX_LoadAudio may be called from any thread and
//                only reads the mixer's format.
//   finalize() : nothing to do, the clip is usable after loadData().
// ---------------------------------------------------------------------------
class AudioClip : public AResource
{
private:
    MIX_Mixer* pMixer;               // not owned, only used to load
    MIX_Audio* pAudio;
    size_t nDecodedBytes;            // 0 for a streamed clip

public:
    AudioClip(const std::string& strKey, const std::string& strPath, MIX_Mixer* pMixer);
    ~AudioClip() override;

    const char* getTypeName() const override { return "audio"; }
    bool loadData() override;
    void unload() override;
    size_t getMemoryBytes() const override { return nDecodedBytes; }

public:
    std::string getName() const;
    MIX_Audio* getAudio() const;
    Sint64 getDurationMS() const;   // -1 when unknown
};
