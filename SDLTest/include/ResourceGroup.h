#pragma once
#include "ADataAsset.h"
#include "AResourceManager.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// ResourceGroup: the list of resources a scene (or a shared part such as the UI)
// needs, declared once. A scene stops writing a load list and a mirrored unload
// list, which drift apart (a key that is loaded but never unloaded stays in memory
// for the rest of the run).
//
//   static ResourceGroup& getResources()
//   {
//       static ResourceGroup resources("Title_Scene");
//       if (resources.getItemCount() == 0)
//       {
//           resources.addTexture("title_screen_pngs/mermaid.png", "Mermaid");
//           resources.addAudio("sounds/Music/Music_Loop.wav", "Music");
//       }
//       return resources;
//   }
//   onLoadResources():   getResources().loadAll();
//   onUnloadResources(): getResources().releaseAll();
//
// Every item takes one reference on its resource, and releaseAll() gives exactly
// those references back. A resource is freed when the last group (or caller)
// holding it lets go, so two groups can ask for the same texture and it is decoded
// once. Only what this group acquired is released.
//
// A key means one file: asking for a key that is loaded from another path logs a
// warning and shares the loaded one (the texture is not replaced).
// Shared groups: a group several scenes need (the UI, or everything the three levels
// have in common) is used with use() / unuse() instead of loadAll() / releaseAll().
// unuse() does not free anything: the group goes idle, and the next scene that calls
// use() finds it still loaded, so a level that follows a level reloads nothing.
// SceneManager calls ResourceGroup::releaseIdle() once the new scene's resources are
// loaded, which frees the groups the new scene did not use.
//
// A rig (addRig) is a .rig.json file plus the textures it lists. The group takes the rig first and,
// as soon as it is loaded, adds the listed textures to its own items (marked as dependent) and loads
// them too, so the rig counts as held only when its textures are. releaseAll() gives the textures back
// and forgets those items again; the next load reads the (possibly edited) rig list afresh.
//
// Loading in the background: loadAsync() starts every item on the worker threads and
// returns at once; the textures, fonts and shaders are finished on the main thread a few
// milliseconds per frame (ResourceLoader::update, called by Runner). isReady() says when
// every item is held, getProgress() feeds a loading bar, and the optional callback is
// called once when the last item has ended. releaseAll() (and the destructor) abandons
// a load that is still running: the references taken for the items that were not ready
// are given back, and the callback is not called. loadAll() on a group that is loading
// waits for it first. A shared group uses useAsync() instead of use().
//
// Main thread only. loadAll() loads synchronously.
// ---------------------------------------------------------------------------
class ResourceGroup
{
public:
    explicit ResourceGroup(const std::string& strName);
    ~ResourceGroup();   // releases what is still held

    ResourceGroup(const ResourceGroup&) = delete;
    ResourceGroup& operator=(const ResourceGroup&) = delete;

    // --- declare (nothing is loaded until loadAll) ---
    ResourceGroup& addTexture(const std::string& strPath, const std::string& strKey);
    // a texture and its companions by naming convention: "<stem>_n<ext>" as
    // "<key>_Normal" and "<stem>_mask<ext>" as "<key>_Mask" (the shimmer shader's
    // normal map and mask), so "gems/mine.png" / "BombS" also gives "BombS_Normal"
    // and "BombS_Mask"
    ResourceGroup& addTextureWithMaps(const std::string& strPath, const std::string& strKey);
    // the numbered frames of a folder, loaded under one key
    ResourceGroup& addTextureFolder(const std::string& strFolder, const std::string& strKey);
    ResourceGroup& addAudio(const std::string& strPath, const std::string& strKey);
    // the files of one key, in order, for animations that are listed by hand
    ResourceGroup& addTextureFrames(const std::string& strKey, const std::vector<std::string>& vecPath);
    // "<prefix>0<ext>" ... "<prefix>N-1<ext>" as the frames of one key
    ResourceGroup& addTextureSequence(const std::string& strKey, const std::string& strPrefix, int nCount, const std::string& strExt);
    // a font file at one size; the key is the file name without ".ttf" / ".otf".
    // Several sizes of the same file share one entry.
    ResourceGroup& addFont(const std::string& strFileName, int nSize);
    // the same with an explicit font key, for code that asks for the font by another name
    ResourceGroup& addFont(const std::string& strFileName, const std::string& strFontKey, int nSize);
    // a code-defined data asset: the factory is only called when the asset is not
    // loaded yet, and the manager owns what it returns
    ResourceGroup& addDataAsset(const std::string& strKey, std::function<ADataAsset*()> factory);
    // a rig file and, once it is loaded, the textures its "textures" list names (see above). With bWithMaps the normal map
    // and the mask of every texture that has them are loaded too, under the keys the gems use ("<key>_Normal", "<key>_Mask"),
    // for RigRenderer::setLit / setShimmer; they are skipped when the shader is not supported (no GPU renderer).
    ResourceGroup& addRig(const std::string& strPath, const std::string& strKey, bool bWithMaps = false);

    // --- load and release ---
    // Loads every item that is not held yet and returns true when all of them are.
    // A failing item is logged and the others still load; calling it again retries
    // only the failed ones.
    bool loadAll();
    // Gives back every reference this group holds. Safe to call when nothing is loaded.
    // On a shared group this frees it whatever the number of users.
    void releaseAll();

    // --- background loading ---
    // called once when a loadAsync() has ended (on the main thread), with the group and
    // true when every item is held
    typedef std::function<void(ResourceGroup&, bool)> DoneCallback;

    struct Progress
    {
        size_t nItems = 0;        // items this load has to bring in
        size_t nFinished = 0;     // ended, loaded or failed
        size_t nFailed = 0;
        size_t nBytes = 0;        // memory of the items loaded so far; the total is not known beforehand
        float fFraction = 0.0f;   // nFinished / nItems, 1 when there is nothing to load
    };

    // Starts loading every item that is not held yet and returns at once. A higher
    // priority is loaded first. A group that is loaded already calls the callback
    // right away; one that is loading only adds the callback.
    void loadAsync(DoneCallback onDone = DoneCallback(), int nPriority = 0);

    // blocks, pumping ResourceLoader::update(), until the load has ended; true when
    // every item is held. For code that needs the group now.
    bool waitUntilReady();

    bool isLoading() const { return nPendingAsync > 0; }
    bool isReady() const { return nPendingAsync == 0 && isLoaded(); }
    Progress getProgress() const;

    // --- shared groups ---
    bool use();       // one more user, loads what is not held (returns false if an item failed)
    void useAsync(DoneCallback onDone = DoneCallback(), int nPriority = 0);   // the same, in the background

    // --- warming (prefetch) ---
    // the lowest priority, so a prefetch never delays what a scene is waiting for
    static constexpr int PREFETCH_PRIORITY = -10;

    // For a scene that knows what comes next (the title knows a level does): loads the group in the
    // background with NO user, at the lowest priority, and keeps it from releaseIdle() while the scene
    // that asked is showing. If the next scene uses the group (use() / useAsync()) it is there already,
    // or finishes from where the prefetch was (its progress carries over). cancelPrefetch() says the
    // scene is leaving: the group stays loaded until the next releaseIdle(), which frees it if nobody
    // took it. A low-memory event frees warm groups too (releaseIdle(true)).
    void prefetchAsync(int nPriority = PREFETCH_PRIORITY);
    void cancelPrefetch();
    bool isWarm() const { return bKeepWarm; }
    void unuse();     // one user fewer; at zero the group stays loaded but idle
    // frees every shared group that has no user; a warm one (prefetchAsync) stays unless bIncludeWarm
    static void releaseIdle(bool bIncludeWarm = false);

    bool isLoaded() const;
    const std::string& getName() const { return strName; }
    size_t getItemCount() const { return vecItem.size(); }
    size_t getHeldCount() const { return nHeld; }
    size_t getFailedCount() const { return nFailed; }   // items the last loadAll() could not load

private:
    enum class Kind { TEXTURE, TEXTURE_FRAMES, TEXTURE_FOLDER, AUDIO, FONT, DATA_ASSET, RIG };

    struct Item
    {
        Kind kind;
        std::string strPath;                       // file, folder or font file name
        std::string strKey;
        std::vector<int> vecSize;                  // fonts: the sizes
        std::vector<std::string> vecPath;          // texture frames: the files, in order
        std::function<ADataAsset*()> factory;      // data assets
        bool bHeld = false;                        // this group holds a reference, the resource is loaded
        bool bRequested = false;                   // loadAsync took a reference, the resource is still loading
        bool bDependent = false;                   // added by a rig once it loaded (a texture it lists); dropped again by releaseAll()
        bool bWithMaps = false;                    // rigs: also load the normal maps and masks of its textures
    };

    // shared with the callbacks of a background load, so a callback that arrives after
    // the group was released or destroyed finds out and does nothing
    struct AsyncState
    {
        ResourceGroup* pGroup = nullptr;
        unsigned nGeneration = 0;
    };

    std::string strName;
    std::vector<Item> vecItem;
    size_t nHeld = 0;
    size_t nFailed = 0;
    size_t nUsers = 0;           // shared groups: scenes that use it right now
    bool bRegistered = false;    // shared groups: listed for releaseIdle()
    bool bKeepWarm = false;      // prefetched: releaseIdle() leaves it alone

    std::shared_ptr<AsyncState> pAsync;
    size_t nPendingAsync = 0;    // items of the running loadAsync() that have not ended
    size_t nAsyncTotal = 0;
    size_t nAsyncFinished = 0;
    size_t nAsyncBytes = 0;
    double dAsyncStartMs = 0.0;
    int nAsyncPriority = 0;      // the priority of the running loadAsync(), for the items a rig adds
    std::vector<DoneCallback> vecDone;

    bool acquire(Item& item);
    void release(Item& item);
    bool startAsync(size_t nIndex, int nPriority);
    std::vector<size_t> addRigTextures(size_t nRigIndex, bool bAsync);
    void onAsyncItem(size_t nIndex, JobResult result);
    void finishAsync();
    void registerShared();
    AResourceManager* getManager(const Item& item) const;
    ResourceGroup& addFontItem(const std::string& strFileName, const std::string& strFontKey, int nSize);
};
