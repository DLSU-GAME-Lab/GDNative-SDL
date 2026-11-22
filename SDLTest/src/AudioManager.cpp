#include "AudioManager.h"
#include "ThreadGuard.h"
#include <algorithm>
#include <iostream>
#include <cstdio>
#include <fstream>

#if defined(__ANDROID__)
#include <spdlog/spdlog.h>
#endif

// Helper function to log SDL errors
void logSDLError(const char* context)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", context, SDL_GetError());
}

// load: both stages run in AudioClip (open + decode); the timer, the log and the
// "loaded" event come from AResourceManager::load. A key that is already loaded
// only gets another reference.
bool AudioManager::load(std::string strPath, std::string strName)
{
    return AResourceManager::load(strPath, strName);
}

// unload: forced. The players that use the clip are stopped first, see
// onResourceUnloading().
void AudioManager::unload(std::string strName)
{
    AResourceManager::unload(strName);
}

AudioClip* AudioManager::getAudioClip(std::string strName)
{
    return static_cast<AudioClip*>(this->find(strName));
}

AResource* AudioManager::createResource(const std::string& strKey, const std::string& strPath)
{
    return new AudioClip(strKey, strPath, this->pMixer);
}

// called by AResourceManager right before a clip is unloaded (unload, the last
// release, unloadAll), while the clip is still valid
void AudioManager::onResourceUnloading(AResourceManager* pManager, AResource* pResource)
{
    ASSERT_MAIN_THREAD();

    AudioClip* pClip = static_cast<AudioClip*>(pResource);

    // Players still using the clip are stopped first, so none is left with a dangling pointer.
    std::vector<AudioPlayer*> vecUsing;
    for (AudioPlayer* pPlayer : this->vecPlaying)
    {
        if (pPlayer && pPlayer->pClip == pClip)
            vecUsing.push_back(pPlayer);
    }
    for (AudioPlayer* pPlayer : vecUsing)
    {
        pPlayer->bCleanUp = true;
        pPlayer->stop();
        this->vecToDestroy.push_back(pPlayer);
    }
    this->cleanUp();
}

void AudioManager::play(AudioPlayer* pPlayer)
{
    ASSERT_MAIN_THREAD();

    if (!pPlayer || !pPlayer->pClip) return;

    pPlayer->play();

    // a player that is played again must not be listed twice
    if (std::find(this->vecPlaying.begin(), this->vecPlaying.end(), pPlayer) == this->vecPlaying.end())
        this->vecPlaying.push_back(pPlayer);
    if (!pPlayer->strKey.empty())
        this->mapPlaying[pPlayer->strKey] = pPlayer;
}

void AudioManager::stop(std::string strKey)
{
    ASSERT_MAIN_THREAD();

    if (!this->mapPlaying.contains(strKey))
        return;

    AudioPlayer* player = this->mapPlaying[strKey];
    player->stop();

    this->vecPlaying.erase(std::remove(this->vecPlaying.begin(),
        this->vecPlaying.end(), player),
        this->vecPlaying.end());

    this->vecToDestroy.push_back(player);

    SDL_Log("[Audio Manager] LOG: Stopping player \"%s\" playing the clip \"%s\"",
        strKey.c_str(), player->pClip->getName().c_str());
}

void AudioManager::stopAll()
{
    ASSERT_MAIN_THREAD();

    SDL_Log("[Audio Manager] LOG: Stopping all audio streams");

    // Stop all active players and queue them for destruction.
    for (auto& player : this->vecPlaying)
    {
        if (player)
        {
            player->bCleanUp = true;
            player->stop();
            this->vecToDestroy.push_back(player);
        }
    }
    // Clear the live lists before cleanUp() so the erase-remove inside it is a
    // no-op, avoids an O(n^2) scan over an already-conceptually-empty list.
    this->vecPlaying.clear();
    this->mapPlaying.clear();

    this->cleanUp();  // deletes all queued players and clears vecToDestroy

    SDL_Log("[Audio Manager] LOG: All audio streams stopped");
}

void AudioManager::update()
{
    ASSERT_MAIN_THREAD();

    // Iterate a snapshot so that cleanUp() can safely mutate vecPlaying below.
    std::vector<AudioPlayer*> snapshot = this->vecPlaying;
    for (auto pPlayer : snapshot)
    {
        if (!pPlayer) continue;

        if (pPlayer->bCleanUp)
            this->vecToDestroy.push_back(pPlayer);
        else
            pPlayer->updateProgress();
    }

    cleanUp();
}

void AudioManager::cleanUp()
{
    ASSERT_MAIN_THREAD();

    // A player can be queued more than once (stopped, then finished), delete each only once.
    std::unordered_set<AudioPlayer*> setDeleted;

    for (int i = (int)this->vecToDestroy.size() - 1; i >= 0; --i)
    {
        AudioPlayer* p = this->vecToDestroy[i];
        if (!p || !setDeleted.insert(p).second) continue;

        // Remove from vecPlaying so no dangling pointer remains after delete.
        this->vecPlaying.erase(
            std::remove(this->vecPlaying.begin(), this->vecPlaying.end(), p),
            this->vecPlaying.end());

        // Only drop the key if it still points at this player (a newer player may own it).
        if (!p->strKey.empty() && this->mapPlaying.contains(p->strKey) && this->mapPlaying[p->strKey] == p)
            this->mapPlaying.erase(p->strKey);

        delete p;
    }
    this->vecToDestroy.clear();
}

void AudioManager::setVolume(std::string strKey, float fVolume)
{
    ASSERT_MAIN_THREAD();

    if (!this->mapPlaying.contains(strKey))
        return;

    this->mapPlaying[strKey]->setVolume(fVolume);
}

void AudioManager::setVolume(AudioGroupTag ETag, float fVolume)
{
    ASSERT_MAIN_THREAD();

    this->mapGroupVolumes[ETag] = fVolume;
    this->setGroupApplied.insert(ETag);

    // running players pick the new group volume up right away
    for (AudioPlayer* pPlayer : this->vecPlaying)
    {
        if (pPlayer) pPlayer->applyGain();
    }

    SDL_Log("[AudioManager] setVolume for tag %d to %.2f", (int)ETag, fVolume);
}

float AudioManager::getVolume(std::string strKey)
{
    if (this->mapPlaying.contains(strKey))
        return this->mapPlaying[strKey]->getVolume();
    return 0.5f;
}

float AudioManager::getVolume(AudioGroupTag ETag)
{
    if (this->mapGroupVolumes.contains(ETag))
        return this->mapGroupVolumes[ETag];
    return 0.5f;
}

bool AudioManager::isPlaying(std::string strKey)
{
    return this->mapPlaying.contains(strKey) && !this->mapPlaying[strKey]->isFinished();
}

MIX_Mixer* AudioManager::getMixer() const
{
    return this->pMixer;
}

float AudioManager::getGroupGain(AudioGroupTag ETag) const
{
    float fGain = 1.0f;

    if (ETag != AudioGroupTag::NONE && ETag != AudioGroupTag::MASTER && this->setGroupApplied.contains(ETag))
        fGain *= this->mapGroupVolumes.at(ETag);

    if (this->setGroupApplied.contains(AudioGroupTag::MASTER))
        fGain *= this->mapGroupVolumes.at(AudioGroupTag::MASTER);

    return fGain;
}

/* * * * * * * * * * * * * * * * * * * * *
 *       SINGLETON-RELATED CONTENT       *
 * * * * * * * * * * * * * * * * * * * * */
AudioManager* AudioManager::P_SHARED_INSTANCE = NULL;

AudioManager::AudioManager()
{
    // clips are unloaded through the base class; this makes sure their players stop first
    this->addListener(this);

    this->pMixer = nullptr;

    // Initialize volume levels
    for (int i = static_cast<int>(AudioGroupTag::MUSIC);
        i <= static_cast<int>(AudioGroupTag::MASTER); i++)
    {
        this->mapGroupVolumes[static_cast<AudioGroupTag>(i)] = 0.5f;
    }

#if defined(__ANDROID__)
    // a bigger device buffer keeps the output from underrunning (crackling) on phones
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "1024");
#endif

    if (!MIX_Init())
    {
        logSDLError("[AudioManager] MIX_Init failed");
        return;
    }

    // One mixer on the default device for the whole game, in the device's own
    // format (NULL spec), so nothing is converted twice on the way out.
    this->pMixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!this->pMixer)
    {
        logSDLError("[AudioManager] MIX_CreateMixerDevice failed");
        MIX_Quit();
        return;
    }

    SDL_Log("[AudioManager] Initialized (SDL_mixer)");
}

AudioManager::~AudioManager()
{
    stopAll();

    // Unload all audio clips (before the mixer goes: MIX_DestroyAudio needs it)
    this->unloadAll();

    if (this->pMixer)
    {
        MIX_DestroyMixer(this->pMixer);
        this->pMixer = nullptr;
        MIX_Quit();
    }
}

void AudioManager::initialize()
{
    ASSERT_MAIN_THREAD();

    if (!P_SHARED_INSTANCE)
    {
        P_SHARED_INSTANCE = new AudioManager();
    }
}

void AudioManager::destroy()
{
    ASSERT_MAIN_THREAD();

    if (P_SHARED_INSTANCE)
    {
        P_SHARED_INSTANCE->stopAll();
        delete P_SHARED_INSTANCE;
        P_SHARED_INSTANCE = NULL;
    }
}

AudioManager* AudioManager::getInstance()
{
    if (!P_SHARED_INSTANCE)
    {
        initialize();
    }
    return P_SHARED_INSTANCE;
}
/* * * * * * * * * * * * * * * * * * * * */