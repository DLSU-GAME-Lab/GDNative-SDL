#pragma once

#include <SDL3/SDL.h>
#include "AResourceManager.h"
#include <vector>
#include <string>
#include <unordered_map>

class TextureResource;

// ---------------------------------------------------------------------------
// TextureManager: the texture registry, on top of AResourceManager. A key owns
// a TextureResource, which holds its frames (one texture for a sprite, several
// for an animation). The functions below keep the old API, so the games don't
// change yet.
//
// Loading a key that already exists:
//   - the same path again only adds a reference (no second texture);
//   - another path is added as one more frame of that key, which is how
//     animations are also built by hand (load a1, load a2 under one key).
// unload() is still forced (whatever the reference count says), as before.
// ---------------------------------------------------------------------------
class TextureManager : public AResourceManager
{
private:
    SDL_Renderer* pRenderer = NULL;
    std::vector<std::string> vecPendingFrame;   // frames handed to createResource() by loadFrames()

    // render device reset: how many times the textures were rebuilt, the old textures that wait to be
    // destroyed, and where each old texture went (collapsed, so an old one of any earlier reset in the
    // window maps to the current texture)
    struct Retired
    {
        SDL_Texture* pTexture;
        int nFramesLeft;
    };
    int nEpoch = 0;
    std::vector<Retired> vecRetired;
    std::unordered_map<SDL_Texture*, SDL_Texture*> mapRemap;

public:
    ~TextureManager();

    const char* getName() const override { return "TextureManager"; }

    // For ResourceGroup: one reference on the key, with these files as its frames
    // in order (a key that is loaded already gets the frames it lacks). False when
    // no reference was taken.
    bool acquireFrames(const std::string& strKey, const std::vector<std::string>& vecPath);

    // The same two in the background, for ResourceGroup: the frames are read and decoded
    // on a worker thread, the textures are created on the main thread. The callback is
    // called once, on the main thread (at once when the key is loaded already, where
    // missing frames are added right here as in the synchronous path). A key that is still
    // loading only gets a reference; the frames of this call are not merged into it.
    // See AResourceManager::loadAsync.
    bool acquireFramesAsync(const std::string& strKey, const std::vector<std::string>& vecPath, int nPriority, LoadCallback onFinished);
    bool loadFromFolderAsync(std::string strPath, const std::string& strName, int nPriority, LoadCallback onFinished);

    // --- render device reset (SDL_EVENT_RENDER_DEVICE_RESET) ---
    // The textures are lost, SDL asks the app to recreate them. reloadAfterDeviceReset() rebuilds
    // every loaded texture from its file (listeners hear "unloading" and "loaded" for each, so the
    // shader materials that used the old textures are dropped) and bumps the epoch. Whatever holds
    // an SDL_Texture* notices the epoch changed and takes the new pointer:
    //     if (nEpoch != TextureManager::getEpoch()) { nEpoch = TextureManager::getEpoch(); p = TextureManager::getInstance()->remap(p); }
    // remap() gives the new pointer of an old one (the old pointer itself when it is not known, then
    // look the texture up by key). The old textures are destroyed only RETIRE_FRAMES frames later by
    // collectRetired(), so code that still has one in hand does not touch freed memory.
    // Returns true when every texture came back. A texture that is still loading in the background
    // has no GPU object yet and is left alone. MAIN THREAD ONLY.
    bool reloadAfterDeviceReset();
    static int getEpoch();
    SDL_Texture* remap(SDL_Texture* pOld) const;
    void collectRetired();   // once per frame (AppLifecycle::update): O(1) when nothing is retired
    static constexpr int RETIRE_FRAMES = 180;

    // return true when the texture (or at least one frame) is available
    bool load(std::string assetPath, std::string strName);
    bool loadFromFolder(std::string strPath, std::string strName);
    void unload(std::string strName);
    std::vector<SDL_Texture*> getTexture(std::string strName, int nStart = -1, int nEnd = -1);
    SDL_Texture* get(const std::string& strName);

    // without copying a vector: one frame by index, and how many frames a key has
    SDL_Texture* getFrame(const std::string& strName, int nIndex) const;
    int getFrameCount(const std::string& strName) const;

protected:
    AResource* createResource(const std::string& strKey, const std::string& strPath) override;

    /* * * * * * * * * * * * * * * * * * * * *
     *       SINGLETON-RELATED CONTENT       *
     * * * * * * * * * * * * * * * * * * * * */
private:
    static TextureManager* P_SHARED_INSTANCE;

private:
    TextureManager() {};
    TextureManager(const TextureManager&) = delete;
    TextureManager& operator=(const TextureManager&) = delete;

private:
    int extractFrameNumber(const std::string& filename);
    void collectFrames(const std::string& strPath, std::vector<std::string>& vecFrameOut);
    bool loadFrames(const std::string& strName, const std::string& strPath, const std::vector<std::string>& vecFrame);
    bool loadFramesAsync(const std::string& strName, const std::string& strPath, const std::vector<std::string>& vecFrame, int nPriority, LoadCallback onFinished);
    TextureResource* findTexture(const std::string& strName) const;

public:
    static void initialize(SDL_Renderer* pRenderer);
    static void destroy();

    static TextureManager* getInstance();
    /* * * * * * * * * * * * * * * * * * * * */
};
