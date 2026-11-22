#include "AResource.h"

AResource::AResource(const std::string& strKey, const std::string& strPath)
    : strKey(strKey)
    , strPath(strPath)
    , state(ResourceState::UNLOADED)
    , bCancelled(false)
    , nRefCount(0)
{}

AResource::~AResource() {}

const char* AResource::getStateName(ResourceState state)
{
    switch (state)
    {
    case ResourceState::UNLOADED: return "unloaded";
    case ResourceState::QUEUED:   return "queued";
    case ResourceState::LOADING:  return "loading";
    case ResourceState::READY:    return "ready";
    case ResourceState::LOADED:   return "loaded";
    case ResourceState::FAILED:   return "failed";
    }
    return "?";
}
