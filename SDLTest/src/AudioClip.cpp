#include "AudioClip.h"
#include "AssetPath.h"

// clips shorter than this are decoded once at load time (cheap to mix, many at once),
// longer ones (music) are streamed from the file so they don't sit decoded in memory
static const Sint64 PREDECODE_MAX_MS = 8000;

AudioClip::AudioClip(const std::string& strKey, const std::string& strPath, MIX_Mixer* pMixer)
	: AResource(strKey, strPath)
	, pMixer(pMixer)
	, pAudio(nullptr)
	, nDecodedBytes(0)
{}

AudioClip::~AudioClip()
{
	this->unload();   // safe to repeat, the manager normally has done it already
}

// loadData: opens the file itself through SDL_mixer (it also reads APK assets on
// Android) and decodes whatever format it supports. The exact path is tried
// first, then the other spellings of the extension (AssetPath::candidates).
bool AudioClip::loadData()
{
	if (!this->pMixer)
	{
		this->setError("no mixer, the audio device could not be opened");
		return false;
	}

	std::string strUsed;
	MIX_Audio* pLoaded = nullptr;
	for (const std::string& strCandidate : AssetPath::candidates(this->getPath()))
	{
		pLoaded = MIX_LoadAudio(this->pMixer, strCandidate.c_str(), false);
		if (pLoaded)
		{
			strUsed = strCandidate;
			break;
		}
	}

	if (!pLoaded)
	{
		this->setError(std::string("MIX_LoadAudio failed for ") + this->getPath() + ": " + SDL_GetError());
		return false;
	}
	SDL_Log("[AudioClip] Loading audio asset: %s", strUsed.c_str());

	// Short clips are loaded again fully decoded.
	bool bDecoded = false;
	Sint64 nFrames = MIX_GetAudioDuration(pLoaded);
	if (!this->isCancelled() && nFrames > 0 && MIX_AudioFramesToMS(pLoaded, nFrames) <= PREDECODE_MAX_MS)
	{
		MIX_Audio* pDecoded = MIX_LoadAudio(this->pMixer, strUsed.c_str(), true);
		if (pDecoded)
		{
			MIX_DestroyAudio(pLoaded);
			pLoaded = pDecoded;
			bDecoded = true;
		}
	}

	this->pAudio = pLoaded;

	SDL_AudioSpec spec;
	nFrames = MIX_GetAudioDuration(this->pAudio);
	if (bDecoded && nFrames > 0 && MIX_GetAudioFormat(this->pAudio, &spec))
	{
		this->nDecodedBytes = (size_t)nFrames * (size_t)SDL_AUDIO_FRAMESIZE(spec);
	}

	SDL_Log("[AudioClip] Loaded audio '%s' (%lld ms, %s) as key '%s'",
		strUsed.c_str(), (long long)this->getDurationMS(), bDecoded ? "decoded" : "streamed", this->getKey().c_str());
	return true;
}

// unload: safe in any state, including after a failed load
void AudioClip::unload()
{
	if (this->pAudio)
	{
		MIX_DestroyAudio(this->pAudio);
		this->pAudio = nullptr;
	}
	this->nDecodedBytes = 0;
}

std::string AudioClip::getName() const
{
	return this->getKey();
}

MIX_Audio* AudioClip::getAudio() const
{
	return this->pAudio;
}

Sint64 AudioClip::getDurationMS() const
{
	if (!this->pAudio) return -1;

	Sint64 nFrames = MIX_GetAudioDuration(this->pAudio);
	if (nFrames < 0) return -1;

	return MIX_AudioFramesToMS(this->pAudio, nFrames);
}
