#pragma once
/*
 * AudioEngine
 *
 * Singleton service for SDL_mixer sound effects and background themes.
 * AudioEngine resolves repo-local sound assets, tracks the active game bundle,
 * and owns the mixer state.
 *
 * Call init() once after the asset root is known, setGameAssetsRoot() and
 * setCurrentGame() before loading a game, and shutdown() during teardown.
 */

#include "pch.hpp"

struct AudioEngine
{
	static AudioEngine& instance()
	{
		static AudioEngine inst;
		return inst;
	}

	bool init(const std::string& rSoundsDir)
	{
		_soundsDir = rSoundsDir;
		bool retVal = false;

		if (_initialized)
			retVal = true;
		else
		{
			if (!MIX_Init())
				std::cerr << "[AudioEngine] Failed to initialize SDL_mixer." << std::endl;
			else
			{
				SDL_AudioSpec spec{};
				spec.freq = 44100;
				spec.format = SDL_AUDIO_S16;
				spec.channels = 2;

				_pMixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
				if (!_pMixer)
				{
					std::cerr << "[AudioEngine] Failed to create SDL_mixer device: " << SDL_GetError() << std::endl;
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
			for (MIX_Track* pTrack : _sfxTracks)
			{
				if (pTrack)
				{
					MIX_StopTrack(pTrack, 0);
					MIX_DestroyTrack(pTrack);
				}
			}
			_sfxTracks.clear();
			for (auto& [path, pAudio] : _audioCache)
			{
				if (pAudio)
					MIX_DestroyAudio(pAudio);
			}
			_audioCache.clear();
			if (_pMixer)
			{
				MIX_DestroyMixer(_pMixer);
				_pMixer = nullptr;
			}
			MIX_Quit();
			_initialized = false;
		}
	}

	void setSoundsDir(const std::string& rDir) { _soundsDir = rDir; }
	void setGameAssetsRoot(const std::string& rRoot) { _gameAssetsRoot = rRoot; }
	void setCurrentGame(const std::string& rGame)
	{
		_currentGame = rGame;
		// Stop the current theme when switching games
		stopTheme();
	}
	void playSfx(const std::string& rName, f32 volume = 1.0f)
	{
		if (_soundEnabled && _initialized && !rName.empty())
		{
			std::string path = resolveSoundPath(rName);
			if (!path.empty())
			{
				MIX_Audio* pAudio = _getOrLoadAudio(path);
				if (!pAudio)
					std::cerr << "[AudioEngine] Failed to load SFX: " << path << std::endl;
				else
				{
					MIX_Track* pTrack = nullptr;
					for (uindex i = 0; i < _sfxTracks.size() && !pTrack; ++i)
					{
						if (_sfxTracks[i] && !MIX_TrackPlaying(_sfxTracks[i]))
							pTrack = _sfxTracks[i];
					}
					if (!pTrack)
					{
						pTrack = MIX_CreateTrack(_pMixer);
						if (pTrack)
							_sfxTracks.push_back(pTrack);
					}
					if (!pTrack)
						std::cerr << "[AudioEngine] Failed to create SFX track for: " << rName << std::endl;
					else
					{
						if (!MIX_SetTrackAudio(pTrack, pAudio))
							std::cerr << "[AudioEngine] Failed to assign audio to SFX track: " << rName << std::endl;
						else
						{
							MIX_SetTrackGain(pTrack, volume);
							MIX_PlayTrack(pTrack, 0);
						}
					}
				}
			}
			else
				std::cerr << "[AudioEngine] SFX not found: " << rName << std::endl;
		}
	}

	void playTheme(const std::string& rName, i32 loopCount = -1, f32 volume = 0.6f)
	{
		if (_musicEnabled && _initialized && !rName.empty())
		{
			if (_currentTheme == rName && _pThemeTrack)
			{ // Already playing this theme
			}
			else
			{
				stopTheme();

				std::string path = resolveSoundPath(rName);
				if (path.empty())
					std::cerr << "[AudioEngine] Theme not found: " << rName << std::endl;
				else
				{
					MIX_Audio* pAudio = _getOrLoadAudio(path);
					if (!pAudio)
						std::cerr << "[AudioEngine] Failed to load theme: " << path << std::endl;
					else
					{
						MIX_Track* pTrack = MIX_CreateTrack(_pMixer);
						if (!pTrack)
							std::cerr << "[AudioEngine] Failed to create theme track for: " << rName << std::endl;
						else
						{
							if (!MIX_SetTrackAudio(pTrack, pAudio))
							{
								std::cerr << "[AudioEngine] Failed to attach theme audio for: " << rName << std::endl;
								MIX_DestroyTrack(pTrack);
							}
							else
							{
								MIX_SetTrackGain(pTrack, volume);
								i32 loops = loopCount;
								if (loops < -1)
									loops = -1;
								MIX_SetTrackLoops(pTrack, loops);
								if (MIX_PlayTrack(pTrack, 0))
								{
									_pThemeTrack = pTrack;
									_currentTheme = rName;
								}
								else
									MIX_DestroyTrack(pTrack);
							}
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
			MIX_StopTrack(_pThemeTrack, 0);
			MIX_DestroyTrack(_pThemeTrack);
			_pThemeTrack = nullptr;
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
	AudioEngine() = default;
	~AudioEngine() { shutdown(); }

	std::string resolveSoundPath(const std::string& rName)
	{
		std::string retVal;

		if (!rName.empty())
		{
			std::vector<std::string> exts = { ".ogg", ".mp3", ".wav", ".flac", ".mod" };

			if (!_gameAssetsRoot.empty() && !_currentGame.empty() && _currentGame != "_default")
			{ // First priority: try the game-specific sounds folder (if not using _default)
				for (const auto& ext : exts)
				{
					std::filesystem::path p = std::filesystem::path(_gameAssetsRoot) / _currentGame / "sounds" / (rName + ext);
					if (std::filesystem::exists(p))
						retVal = p.string();
				}
			}

			if (retVal.empty())
			{ // Second priority: fall back to default sounds dir
				for (const auto& ext : exts)
				{
					std::filesystem::path p = std::filesystem::path(_soundsDir) / (rName + ext);
					if (std::filesystem::exists(p))
						retVal = p.string();
				}
			}

			if (retVal.empty())
			{ // Third priority: try direct file (no extension)
				std::filesystem::path direct = std::filesystem::path(_soundsDir) / rName;
				if (std::filesystem::exists(direct))
					retVal = direct.string();
			}
		}

		return retVal;
	}

	MIX_Audio* _getOrLoadAudio(const std::string& rPath)
	{
		MIX_Audio* retVal = nullptr;
		auto it = _audioCache.find(rPath);
		if (it != _audioCache.end())
			retVal = it->second;
		else
		{
			retVal = MIX_LoadAudio(_pMixer, rPath.c_str(), false);
			if (retVal)
				_audioCache[rPath] = retVal;
		}
		return retVal;
	}

	MIX_Mixer* _pMixer = nullptr;
	MIX_Track* _pThemeTrack = nullptr;
	std::vector<MIX_Track*> _sfxTracks;
	std::unordered_map<std::string, MIX_Audio*> _audioCache;
	bool _initialized = false;
	std::string _soundsDir;
	std::string _gameAssetsRoot;
	std::string _currentGame = "_default";
	std::string _currentTheme;
	bool _soundEnabled = true;
	bool _musicEnabled = true;
};
