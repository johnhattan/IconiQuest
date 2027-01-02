#pragma once
/*
 * Audio
 *
 * Singleton service for SDL_mixer sound effects and background themes.
 * Audio resolves repo-local sound assets, tracks the active game bundle,
 * and owns the mixer state.
 *
 * Call init() once after the asset root is known, setGameAssetsRoot() and
 * setCurrentGame() before loading a game, and shutdown() during teardown.
 */

#include "pch.hpp"

struct Audio
{
	static Audio& instance()
	{
		static Audio inst;
		return inst;
	}

	Audio(const Audio&) = nullfn;
	Audio& operator=(const Audio&) = nullfn;
	Audio(Audio&&) = nullfn;
	Audio& operator=(Audio&&) = nullfn;

	bool init(const std::string& rSoundsDir)
	{
		_soundsDir = rSoundsDir;
		_pathCache.clear();
		bool retVal = false;

		if (_initialized)
			retVal = true;
		else
		{
			if (!MIX_Init())
				std::cerr << "[Audio] Failed to initialize SDL_mixer." << std::endl;
			else
			{
				SDL_AudioSpec spec{};
				spec.freq = 44100;
				spec.format = SDL_AUDIO_S16;
				spec.channels = 2;

				_pMixer.reset(MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec));
				if (!_pMixer)
				{
					std::cerr << "[Audio] Failed to create SDL_mixer device: " << SDL_GetError() << std::endl;
					MIX_Quit();
				}
				else
				{
					_initialized = true;
					retVal = true;
				}
			}
		}

		return retVal;
	}

	void shutdown()
	{
		if (_initialized)
		{
			stopTheme();
			_sfxTracks.clear();
			_audioCache.clear();
			_pathCache.clear();
			_pMixer.reset();
			MIX_Quit();
			_initialized = false;
		}
	}

	void setSoundsDir(const std::string& rDir)
	{
		if (_soundsDir != rDir)
		{
			_soundsDir = rDir;
			_pathCache.clear();
		}
	}

	void setGameAssetsRoot(const std::string& rRoot)
	{
		if (_gameAssetsRoot != rRoot)
		{
			_gameAssetsRoot = rRoot;
			_pathCache.clear();
		}
	}

	void setCurrentGame(const std::string& rGame)
	{
		_currentGame = rGame;
		_pathCache.clear();
		stopTheme();
	}

	void playSfx(const std::string& rName, f32 volume = 1.0f)
	{
		if (_soundEnabled && _initialized && !rName.empty())
		{
			std::string path = resolveSoundPath(rName);
			if (!path.empty())
			{
				observer_ptr<MIX_Audio> pAudio = _getOrLoadAudio(path);
				if (!pAudio)
					std::cerr << "[Audio] Failed to load SFX: " << path << std::endl;
				else
				{
					observer_ptr<MIX_Track> pTrack = nullptr;
					for (uindex i = 0; i < _sfxTracks.size() && !pTrack; ++i)
					{
						if (_sfxTracks[i] && !MIX_TrackPlaying(_sfxTracks[i].get()))
							pTrack = _sfxTracks[i].get();
					}
					if (!pTrack)
					{
						MixTrackPtr pNewTrack(MIX_CreateTrack(_pMixer.get()));
						if (pNewTrack)
						{
							pTrack = pNewTrack.get();
							_sfxTracks.push_back(std::move(pNewTrack));
						}
					}
					if (!pTrack)
						std::cerr << "[Audio] Failed to create SFX track for: " << rName << std::endl;
					else if (!MIX_SetTrackAudio(pTrack.get(), pAudio.get()))
						std::cerr << "[Audio] Failed to assign audio to SFX track: " << rName << std::endl;
					else
					{
						MIX_SetTrackGain(pTrack.get(), volume);
						MIX_PlayTrack(pTrack.get(), 0);
					}
				}
			}
			else
				std::cerr << "[Audio] SFX not found: " << rName << std::endl;
		}
	}

	void playTheme(const std::string& rName, i32 loopCount = -1, f32 volume = 0.6f)
	{
		if (_musicEnabled && _initialized && !rName.empty() && !(_currentTheme == rName && _pThemeTrack))
		{
			stopTheme();

			std::string path = resolveSoundPath(rName);
			if (path.empty())
				std::cerr << "[Audio] Theme not found: " << rName << std::endl;
			else
			{
				observer_ptr<MIX_Audio> pAudio = _getOrLoadAudio(path);
				if (!pAudio)
					std::cerr << "[Audio] Failed to load theme: " << path << std::endl;
				else
				{
					MixTrackPtr pTrack(MIX_CreateTrack(_pMixer.get()));
					if (!pTrack)
						std::cerr << "[Audio] Failed to create theme track for: " << rName << std::endl;
					else if (!MIX_SetTrackAudio(pTrack.get(), pAudio.get()))
						std::cerr << "[Audio] Failed to attach theme audio for: " << rName << std::endl;
					else
					{
						MIX_SetTrackGain(pTrack.get(), volume);
						MIX_SetTrackLoops(pTrack.get(), std::max(loopCount, -1));
						if (MIX_PlayTrack(pTrack.get(), 0))
						{
							_pThemeTrack = std::move(pTrack);
							_currentTheme = rName;
						}
					}
				}
			}
		}
	}

	void stopTheme()
	{
		if (_initialized && _pThemeTrack)
		{
			_pThemeTrack.reset();
			_currentTheme.clear();
		}
	}

	void toggleSound() { _soundEnabled = !_soundEnabled; }
	void toggleMusic()
	{
		_musicEnabled = !_musicEnabled;
		if (!_musicEnabled)
			stopTheme();
	}

	bool isSoundEnabled() const { return _soundEnabled; }
	bool isMusicEnabled() const { return _musicEnabled; }

private:
	Audio() = default;
	~Audio() { shutdown(); }

	std::string resolveSoundPath(const std::string& rName)
	{
		std::string retVal;
		if (!rName.empty())
		{
			auto itCached = _pathCache.find(rName);
			if (itCached != _pathCache.end())
				retVal = itCached->second;
			else
			{
				static constexpr std::array<std::string_view, 5> kExts = { ".ogg", ".mp3", ".wav", ".flac", ".mod" };

				if (!_gameAssetsRoot.empty() && !_currentGame.empty() && _currentGame != "_default")
					retVal = findFirstExistingFile(std::filesystem::path(_gameAssetsRoot) / _currentGame / "sounds", rName, kExts);

				if (retVal.empty())
					retVal = findFirstExistingFile(std::filesystem::path(_soundsDir), rName, kExts);

				if (retVal.empty())
				{
					std::filesystem::path direct = std::filesystem::path(_soundsDir) / rName;
					if (std::filesystem::exists(direct))
						retVal = direct.string();
				}

				_pathCache[rName] = retVal;
			}
		}
		return retVal;
	}

	observer_ptr<MIX_Audio> _getOrLoadAudio(const std::string& rPath)
	{
		observer_ptr<MIX_Audio> retVal = nullptr;
		auto it = _audioCache.find(rPath);
		if (it != _audioCache.end())
			retVal = it->second.get();
		else
		{
			MixAudioPtr pLoaded(MIX_LoadAudio(_pMixer.get(), rPath.c_str(), false));
			if (pLoaded)
			{
				retVal = pLoaded.get();
				_audioCache.emplace(rPath, std::move(pLoaded));
			}
		}
		return retVal;
	}

	// _pMixer is declared before tracks/audio so reverse-order destruction frees children first.
	MixMixerPtr _pMixer;
	MixTrackPtr _pThemeTrack;
	std::vector<MixTrackPtr> _sfxTracks;
	std::unordered_map<std::string, MixAudioPtr> _audioCache;
	std::unordered_map<std::string, std::string> _pathCache;
	bool _initialized = false;
	std::string _soundsDir;
	std::string _gameAssetsRoot;
	std::string _currentGame = "_default";
	std::string _currentTheme;
	bool _soundEnabled = true;
	bool _musicEnabled = true;
};
