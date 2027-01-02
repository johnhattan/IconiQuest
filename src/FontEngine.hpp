#pragma once
/*
 * FontEngine
 *
 * Singleton text rendering service backed by SDL_ttf.  It loads the UI font,
 * renders wrapped or centered text into logical rectangles, and provides text
 * dimensions for bubble and panel layout calculations.
 *
 * Optional render scaling is applied by callers and FontEngine for high-DPI
 * output.  The service caches no public text state and should be shutdown with
 * the rest of the SDL subsystem teardown.
 */

#include "pch.hpp"

struct FontEngine
{
	static FontEngine& instance()
	{
		static FontEngine s_instance;
		return s_instance;
	}

	FontEngine(const FontEngine&) = nullfn;
	FontEngine& operator=(const FontEngine&) = nullfn;
	FontEngine(FontEngine&&) = nullfn;
	FontEngine& operator=(FontEngine&&) = nullfn;

	bool init(const std::string& rFontPath, i32 pointSize = 24)
	{
		bool retVal = false;
		if (!_initialized)
		{
			if (TTF_Init())
				_initialized = true;
			else
				std::cerr << "[FontEngine] Failed to init SDL_ttf: " << SDL_GetError() << std::endl;
		}

		if (_initialized)
		{
			TtfFontPtr pFont(TTF_OpenFont(rFontPath.c_str(), static_cast<f32>(pointSize)));
			if (pFont)
			{
				_pFont = std::move(pFont);
				std::cout << "[FontEngine] Successfully loaded font: " << rFontPath << " at " << pointSize << "pt" << std::endl;
				retVal = true;
			}
			else
				std::cerr << "[FontEngine] Failed to load font from " << rFontPath << ": " << SDL_GetError() << std::endl;
		}

		return retVal;
	}

	void shutdown()
	{
		_pFont.reset();
		if (_initialized)
		{
			TTF_Quit();
			_initialized = false;
		}
	}

	void renderText(SDL_Renderer* pRenderer, const std::string& rText, const f32Point& rPos, const Color& rColor)
	{
		if (_pFont && pRenderer && !rText.empty())
		{
			std::string unescaped = unescapeText(rText);

			SDL_Color color = { rColor.r, rColor.g, rColor.b, rColor.a };
			SdlSurfacePtr pSurface(TTF_RenderText_Blended(_pFont.get(), unescaped.c_str(), unescaped.length(), color));
			if (pSurface)
			{
				SdlTexturePtr pTexture(SDL_CreateTextureFromSurface(pRenderer, pSurface.get()));
				if (pTexture)
				{
					f32 w = 0.0f, h = 0.0f;
					SDL_GetTextureSize(pTexture.get(), &w, &h);
					SDL_FRect dstRect = { rPos.x, rPos.y, w, h };
					SDL_RenderTexture(pRenderer, pTexture.get(), nullptr, &dstRect);
				}
				else
					std::cerr << "[FontEngine] Failed to create text texture: " << SDL_GetError() << std::endl;
			}
			else
				std::cerr << "[FontEngine] Failed to render text surface: " << SDL_GetError() << std::endl;
		}
	}

	void renderText(SDL_Renderer* pRenderer, const std::string& rText, const f32Rectangle& rRect, const Color& rColor, bool centered = false, f32 scale = 1.0f)
	{
		if (_pFont && pRenderer && !rText.empty())
		{
			std::string unescaped = unescapeText(rText);

			// Split text by newlines
			std::vector<std::string> lines;
			std::stringstream ss(unescaped);
			std::string line;
			while (std::getline(ss, line))
				lines.push_back(std::move(line));

			if (!unescaped.empty() && unescaped.back() == '\n')
				lines.emplace_back();

			if (!lines.empty())
			{
				SDL_Color color = { rColor.r, rColor.g, rColor.b, rColor.a };
				f32 defaultLineH = static_cast<f32>(TTF_GetFontHeight(_pFont.get())) * scale;

				// Render each non-empty line once to measure and reuse for drawing
				f32 totalHeight = 0.0f;
				std::vector<f32> lineHeights;
				std::vector<SdlSurfacePtr> lineSurfaces;
				lineHeights.reserve(lines.size());
				lineSurfaces.reserve(lines.size());

				for (const auto& rLine : lines)
				{
					SdlSurfacePtr pSurf;
					f32 h = defaultLineH;
					if (!rLine.empty())
					{
						pSurf.reset(TTF_RenderText_Blended(_pFont.get(), rLine.c_str(), rLine.length(), color));
						if (pSurf)
							h = static_cast<f32>(pSurf->h) * scale;
					}
					lineHeights.push_back(h);
					lineSurfaces.push_back(std::move(pSurf));
					totalHeight += h;
				}

				f32 currentY = centered ? (rRect.y + (rRect.h - totalHeight) * 0.5f) : rRect.y;

				for (uindex i = 0; i < lineSurfaces.size(); ++i)
				{
					if (lineSurfaces[i])
					{
						SdlTexturePtr pTexture(SDL_CreateTextureFromSurface(pRenderer, lineSurfaces[i].get()));
						if (pTexture)
						{
							f32 w = 0.0f, h = 0.0f;
							SDL_GetTextureSize(pTexture.get(), &w, &h);
							w *= scale;
							h *= scale;

							f32 x = centered ? (rRect.x + (rRect.w - w) * 0.5f) : rRect.x;
							SDL_FRect dstRect = { x, currentY, w, h };
							SDL_RenderTexture(pRenderer, pTexture.get(), nullptr, &dstRect);
						}
					}
					currentY += lineHeights[i];
				}
			}
		}
	}

	i32 getTextWidth(const std::string& rText) const
	{
		i32 maxWidth = 0;

		if (_pFont && !rText.empty())
		{
			std::string unescaped = unescapeText(rText);
			std::stringstream ss(unescaped);
			std::string line;
			while (std::getline(ss, line))
			{
				if (!line.empty())
				{
					i32 w = 0;
					TTF_MeasureString(_pFont.get(), line.c_str(), line.length(), 0, &w, nullptr);
					maxWidth = std::max(maxWidth, w);
				}
			}
		}

		return maxWidth;
	}

	i32 getTextHeight(const std::string& rText) const
	{
		i32 height = 0;

		if (_pFont && !rText.empty())
		{
			std::string unescaped = unescapeText(rText);
			i32 lineHeight = TTF_GetFontHeight(_pFont.get());

			i32 lineCount = 1;
			for (char c : unescaped)
				if (c == '\n')
					lineCount++;

			height = lineHeight * lineCount;
		}

		return height;
	}

private:
	FontEngine() = default;
	~FontEngine() { shutdown(); }

	std::string unescapeText(const std::string& rText) const
	{
		std::string result;
		result.reserve(rText.length());

		for (uindex i = 0; i < rText.length(); ++i)
		{
			if (rText[i] == '\\' && i + 1 < rText.length() && rText[i + 1] == 'n')
			{
				result += '\n';
				++i;
			}
			else
				result += rText[i];
		}

		return result;
	}

	TtfFontPtr _pFont;
	bool _initialized = false;
};
