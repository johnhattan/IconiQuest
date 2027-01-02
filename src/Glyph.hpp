#pragma once
/*
 * Glyph
 *
 * Defines GlyphCache (shared texture/SVG/FontAwesome asset cache),
 * GlyphContainer (common base class for Location and Pod), and Glyph
 * (the runtime representation for an interactive map object).
 *
 * Behavior hooks (onTap, onDrag, onDrop, etc.) are stored as tilde-BASIC
 * scripts in props.  Pointer relationships to GlyphContainer and parent Glyph
 * are observational, not owning.
 */

#include "pch.hpp"

#include "FontAwesomeIcons.hpp"
#include "iqfwd.hpp"

class GlyphCache
{
public:
	static GlyphCache& instance()
	{
		static GlyphCache sInstance;
		return sInstance;
	}

	GlyphCache(const GlyphCache&) = nullfn;
	GlyphCache& operator=(const GlyphCache&) = nullfn;
	GlyphCache(GlyphCache&&) = nullfn;
	GlyphCache& operator=(GlyphCache&&) = nullfn;

	bool init(SDL_Renderer* pRenderer, const std::string& rImagesDir)
	{
		_pRenderer = pRenderer;
		_imagesDir = rImagesDir;
		_pathCache.clear();

		std::filesystem::path fontsDir = std::filesystem::path(rImagesDir).parent_path() / "fonts";
		static constexpr std::array<std::string_view, 2> kFontNames = { "FontAwesome-Regular.ttf", "FontAwesome-Regular.otf" };
		for (usize fontIndex = 0; fontIndex < kFontNames.size() && !_pFontAwesomeFont; ++fontIndex)
		{
			std::filesystem::path fontPath = fontsDir / kFontNames[fontIndex];
			if (std::filesystem::exists(fontPath))
			{
				if (!TTF_WasInit())
					TTF_Init();
				_pFontAwesomeFont.reset(TTF_OpenFont(fontPath.string().c_str(), 48));
				if (_pFontAwesomeFont)
					std::cout << "[GlyphCache] Loaded FontAwesome font: " << fontPath.string() << std::endl;
			}
		}
		return true;
	}

	void shutdown()
	{
		clear();
		_pRenderer = nullptr;
		_pFontAwesomeFont.reset();
	}

	void setImagesDir(const std::string& rDir)
	{
		if (_imagesDir != rDir)
		{
			clear();
			_imagesDir = rDir;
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
		clear();
	}

	const std::string& getImagesDir() const { return _imagesDir; }

	void clear()
	{
		_textures.clear();
		_pathCache.clear();
	}

	bool isFromFontAwesome(std::string_view glyphName) const
	{
		return FontAwesome::hasIcon(glyphName);
	}

	observer_ptr<SDL_Texture> getTexture(const std::string& rGlyphName, i32 targetW = 0, i32 targetH = 0, const std::string& rTintHex = "")
	{
		observer_ptr<SDL_Texture> retVal;
		if (_pRenderer && !rGlyphName.empty())
		{
			i32 bucketW = (targetW > 0) ? std::max(64, ((targetW + 31) / 32) * 32) : 0;
			i32 bucketH = (targetH > 0) ? std::max(64, ((targetH + 31) / 32) * 32) : 0;
			const std::string& rPath = _resolvePath(rGlyphName);
			bool isSvg = (rPath.size() >= 4 && rPath.compare(rPath.size() - 4, 4, ".svg") == 0);
			std::string cacheKey = (isSvg && bucketW > 0 && bucketH > 0) ? fmt::format("{}@{}x{}", rGlyphName, bucketW, bucketH) : rGlyphName;
			if (!rTintHex.empty() && !isFromFontAwesome(rGlyphName))
				cacheKey += "@" + rTintHex;

			auto it = _textures.find(cacheKey);
			if (it != _textures.end())
			{
				retVal = it->second.get();
			}
			else
			{
				auto createTintedTexture = [&](SDL_Surface* pSurf) -> SdlTexturePtr {
					SdlTexturePtr pTex;
					if (pSurf && !rTintHex.empty())
					{
						Color tint = Color::fromHex(rTintHex);
						SdlSurfacePtr pConverted;
						SDL_Surface* pRgba = pSurf;
						if (pSurf->format != SDL_PIXELFORMAT_RGBA32)
						{
							pConverted.reset(SDL_ConvertSurface(pSurf, SDL_PIXELFORMAT_RGBA32));
							pRgba = pConverted.get();
						}
						if (pRgba)
						{
							u8* pixels = static_cast<u8*>(pRgba->pixels);
							for (int y = 0; y < pRgba->h; ++y)
							{
								u8* row = pixels + y * pRgba->pitch;
								for (int x = 0; x < pRgba->w; ++x)
								{
									row[x * 4 + 0] = tint.r;
									row[x * 4 + 1] = tint.g;
									row[x * 4 + 2] = tint.b;
									row[x * 4 + 3] = static_cast<u8>((static_cast<u16>(row[x * 4 + 3]) * tint.a) / 255);
								}
							}
							pTex.reset(SDL_CreateTextureFromSurface(_pRenderer.get(), pRgba));
						}
					}
					else if (pSurf)
					{
						pTex.reset(SDL_CreateTextureFromSurface(_pRenderer.get(), pSurf));
					}
					return pTex;
				};

				SdlTexturePtr pLoaded;
				if (!rPath.empty() && rPath.rfind("fontawesome:", 0) == 0)
				{
					pLoaded = _renderFontAwesomeGlyph(rGlyphName);
				}
				else if (!rPath.empty() && isSvg)
				{
					auto doc = lunasvg::Document::loadFromFile(rPath);
					if (doc)
					{
						i32 renderW = (bucketW > 0) ? bucketW : std::max(64, static_cast<i32>(doc->width()));
						i32 renderH = (bucketH > 0) ? bucketH : std::max(64, static_cast<i32>(doc->height()));
						lunasvg::Bitmap bitmap = doc->renderToBitmap(renderW, renderH);
						if (!bitmap.isNull())
						{
							bitmap.convertToRGBA();
							SdlSurfacePtr pSurface(SDL_CreateSurfaceFrom(
							    static_cast<int>(bitmap.width()),
							    static_cast<int>(bitmap.height()),
							    SDL_PIXELFORMAT_RGBA32,
							    bitmap.data(),
							    static_cast<int>(bitmap.stride())));
							pLoaded = createTintedTexture(pSurface.get());
						}
					}
				}
				else if (!rPath.empty())
				{
					SdlSurfacePtr pSurface(SDL_LoadPNG(rPath.c_str()));
					pLoaded = createTintedTexture(pSurface.get());
				}

				retVal = pLoaded.get();
				_textures.emplace(std::move(cacheKey), std::move(pLoaded));
			}
		}
		return retVal;
	}

	std::vector<std::string> getAllGlyphs() const
	{
		std::vector<std::string> retVal;
		if (std::filesystem::exists(_imagesDir))
		{
			for (const auto& rEntry : std::filesystem::directory_iterator(_imagesDir))
			{
				if (rEntry.is_regular_file())
				{
					std::string extension = rEntry.path().extension().string();
					if (extension == ".svg" || extension == ".png")
						retVal.push_back(rEntry.path().stem().string());
				}
			}
			std::sort(retVal.begin(), retVal.end());
		}
		return retVal;
	}

	void renderNineSlice(
	    const std::string& rGlyphName,
	    const f32Rectangle& rDst,
	    f32 cornerPx = 16.0f,
	    f32 dpiScale = 1.0f,
	    f32 alpha = 1.0f)
	{
		if (_pRenderer && rDst.w > 0.0f && rDst.h > 0.0f)
		{
			i32 rasterSize = std::max(64, static_cast<i32>(std::lround(64.0f * dpiScale)));
			observer_ptr<SDL_Texture> pTexture = getTexture(rGlyphName, rasterSize, rasterSize);
			SDL_FRect dest = toSdlRect(rDst);
			if (pTexture)
			{
				f32 texW = 0.0f;
				f32 texH = 0.0f;
				SDL_GetTextureSize(pTexture.get(), &texW, &texH);
				f32 minTex = std::min(texW, texH);
				f32 cornerRatio = std::clamp(cornerPx / 64.0f, 0.05f, 0.45f);
				f32 srcCorner = minTex * cornerRatio;
				f32 targetCorner = std::min(cornerPx * dpiScale, std::min(rDst.w, rDst.h) * 0.49f);
				f32 cornerScale = (srcCorner > 0.0f) ? (targetCorner / srcCorner) : 1.0f;

				SDL_SetTextureColorMod(pTexture.get(), 255, 255, 255);
				SDL_SetTextureAlphaModFloat(pTexture.get(), alpha);
				SDL_RenderTexture9Grid(_pRenderer.get(), pTexture.get(), nullptr, srcCorner, srcCorner, srcCorner, srcCorner, cornerScale, &dest);
			}
			else
			{
				SDL_SetRenderDrawColor(_pRenderer.get(), 220, 220, 225, static_cast<Uint8>(alpha * 255.0f));
				SDL_RenderFillRect(_pRenderer.get(), &dest);
				SDL_SetRenderDrawColor(_pRenderer.get(), 50, 50, 60, static_cast<Uint8>(alpha * 255.0f));
				SDL_RenderRect(_pRenderer.get(), &dest);
			}
		}
	}

	void renderBlankBackground(const f32Rectangle& rDst, f32 alpha = 1.0f)
	{
		observer_ptr<SDL_Texture> pTexture = getTexture("_blank");
		SDL_FRect dest = toSdlRect(rDst);
		if (pTexture)
		{
			SDL_SetTextureAlphaModFloat(pTexture.get(), alpha);
			SDL_RenderTexture(_pRenderer.get(), pTexture.get(), nullptr, &dest);
		}
		else if (_pRenderer)
		{
			SDL_SetRenderDrawColor(_pRenderer.get(), 180, 180, 180, (Uint8)(alpha * 200.0f));
			SDL_RenderFillRect(_pRenderer.get(), &dest);
		}
	}

	void renderGlyph(
	    const std::string& rGlyphName,
	    const f32Rectangle& rDst,
	    f32 rotation = 0.0f,
	    bool flipH = false,
	    bool flipV = false,
	    f32 alpha = 1.0f,
	    const std::string& rTintHex = "")
	{
		if (_pRenderer && !rGlyphName.empty() && rGlyphName != "blank" && rGlyphName != "_blank_ignore")
		{
			observer_ptr<SDL_Texture> pTexture = getTexture(rGlyphName, static_cast<i32>(rDst.w), static_cast<i32>(rDst.h), rTintHex);
			if (pTexture)
			{
				bool isFa = isFromFontAwesome(rGlyphName);
				f32 finalAlpha = alpha;
				if (isFa && !rTintHex.empty())
				{
					Color tint = Color::fromHex(rTintHex);
					SDL_SetTextureColorMod(pTexture.get(), tint.r, tint.g, tint.b);
					finalAlpha *= (tint.a / 255.0f);
				}
				else
				{
					SDL_SetTextureColorMod(pTexture.get(), 255, 255, 255);
				}
				SDL_SetTextureAlphaModFloat(pTexture.get(), finalAlpha);
				SDL_FRect dest = { rDst.x, rDst.y, rDst.w, rDst.h };
				if (isFa)
				{
					f32 scaledW = dest.w * 0.75f;
					f32 scaledH = dest.h * 0.75f;
					dest.x += (dest.w - scaledW) * 0.5f;
					dest.y += (dest.h - scaledH) * 0.5f;
					dest.w = scaledW;
					dest.h = scaledH;
				}

				SDL_FlipMode flip = SDL_FLIP_NONE;
				if (flipH && flipV)
					flip = SDL_FLIP_HORIZONTAL_AND_VERTICAL;
				else if (flipH)
					flip = SDL_FLIP_HORIZONTAL;
				else if (flipV)
					flip = SDL_FLIP_VERTICAL;

				if (rotation != 0.0f || flip != SDL_FLIP_NONE)
					SDL_RenderTextureRotated(_pRenderer.get(), pTexture.get(), nullptr, &dest, (double)rotation, nullptr, flip);
				else
					SDL_RenderTexture(_pRenderer.get(), pTexture.get(), nullptr, &dest);
			}
			else
			{
				SDL_SetRenderDrawColor(_pRenderer.get(), 100, 150, 200, (Uint8)(alpha * 255.0f));
				SDL_FRect dest = { rDst.x, rDst.y, rDst.w, rDst.h };
				SDL_RenderFillRect(_pRenderer.get(), &dest);
				SDL_SetRenderDrawColor(_pRenderer.get(), 255, 255, 255, (Uint8)(alpha * 255.0f));
				SDL_RenderRect(_pRenderer.get(), &dest);
			}
		}
	}

private:
	GlyphCache() = default;
	~GlyphCache() { shutdown(); }

	const std::string& _resolvePath(const std::string& rGlyphName)
	{
		auto itCached = _pathCache.find(rGlyphName);
		if (itCached == _pathCache.end())
		{
			std::string resolved;
			if (!rGlyphName.empty())
			{
				static constexpr std::array<std::string_view, 2> kExts = { ".svg", ".png" };
				bool isDefaultGame = _currentGame.empty() || _currentGame == "_default";

				if (!isDefaultGame && !_gameAssetsRoot.empty())
					resolved = findFirstExistingFile(std::filesystem::path(_gameAssetsRoot) / _currentGame / "images", rGlyphName, kExts);

				if (resolved.empty())
					resolved = findFirstExistingFile(std::filesystem::path(_imagesDir), rGlyphName, kExts);

				if (resolved.empty())
				{
					std::filesystem::path direct = std::filesystem::path(_imagesDir) / rGlyphName;
					if (std::filesystem::exists(direct))
						resolved = direct.string();
				}

				if (resolved.empty() && FontAwesome::hasIcon(rGlyphName))
					resolved = "fontawesome:" + rGlyphName;
			}
			itCached = _pathCache.emplace(rGlyphName, std::move(resolved)).first;
		}
		return itCached->second;
	}

	SdlTexturePtr _renderFontAwesomeGlyph(const std::string& rGlyphName)
	{
		SdlTexturePtr retVal;
		if (_pFontAwesomeFont && _pRenderer)
		{
			u32 codepoint = 0;
			if (FontAwesome::findIcon(rGlyphName, codepoint))
			{
				SdlSurfacePtr pSurface(TTF_RenderGlyph_Blended(_pFontAwesomeFont.get(), codepoint, SDL_Color{ 0, 0, 0, 255 }));
				if (pSurface)
					retVal.reset(SDL_CreateTextureFromSurface(_pRenderer.get(), pSurface.get()));
			}
		}
		return retVal;
	}

	observer_ptr<SDL_Renderer> _pRenderer;
	std::string _imagesDir;
	std::string _gameAssetsRoot;
	std::string _currentGame = "_default";
	std::unordered_map<std::string, SdlTexturePtr> _textures;
	std::unordered_map<std::string, std::string> _pathCache;
	TtfFontPtr _pFontAwesomeFont;
};

struct Glyph
{
	std::string id;
	std::string name;
	observer_ptr<GlyphContainer> pLocation;
	observer_ptr<Glyph> pParent;
	std::vector<std::unique_ptr<Glyph>> children;
	PropertyDictionary props;

	Glyph(const std::string& rName, observer_ptr<GlyphContainer> pLocation, const f32Point& rPos, const f32Size& rSize);
	Glyph(const std::string& rName, observer_ptr<GlyphContainer> pLocation, const f32Point& rPos) : Glyph(rName, pLocation, rPos, f32Size(48.0f, 48.0f)) {}
	Glyph(const std::string& rName, observer_ptr<GlyphContainer> pLocation) : Glyph(rName, pLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f)) {}

	~Glyph() = default;
	Glyph(const Glyph&) = nullfn;
	Glyph& operator=(const Glyph&) = nullfn;
	Glyph(Glyph&&) = nullfn;
	Glyph& operator=(Glyph&&) = nullfn;

	const std::string& getId() const { return id.empty() ? name : id; }
	void setId(const std::string& rId) { id = rId; }
	const std::string& getName() const { return name; }
	void setName(const std::string& rName)
	{
		name = rName;
		props.set("name", rName);
	}

	observer_ptr<GlyphContainer> getLocation() const { return pLocation; }
	void setLocation(observer_ptr<GlyphContainer> pLoc);

	observer_ptr<Glyph> getParent() const { return pParent; }
	void setParent(observer_ptr<Glyph> pParentGlyph) { pParent = pParentGlyph; }
	const std::vector<std::unique_ptr<Glyph>>& getChildren() const { return children; }
	std::vector<std::unique_ptr<Glyph>>& getChildren() { return children; }

	void addChild(std::unique_ptr<Glyph> pChild);
	std::unique_ptr<Glyph> removeChild(observer_ptr<Glyph> pTarget);
	observer_ptr<Glyph> findChild(const std::string& rName) const;
	bool isDescendantOf(observer_ptr<Glyph> pAncestor) const;

	PropertyDictionary& getProps() { return props; }
	const PropertyDictionary& getProps() const { return props; }

	f32Point getPos() const;
	void setPos(const f32Point& rPos);
	f32Point getWorldPos() const;
	void setWorldPos(const f32Point& rWorldPos);
	void animateTo(const f32Point& rTarget, f32 duration, const std::string& rEasing = "linear");
	f32Point getOrgPos() const { return { props.getOrgFloat("x", 0.0f), props.getOrgFloat("y", 0.0f) }; }

	f32 getWidth() const;
	f32 getHeight() const;
	void setSize(f32 w, f32 h);

	f32Rectangle getBounds() const;
	bool isHidden() const;
	void setHidden(bool hidden);

	bool isDraggable() const;
	bool isDrawBackground() const;
	std::string getActiveGlyph() const;

	f32 getRotation() const;
	bool isFlipHoriz() const;
	bool isFlipVert() const;

	void onPlace();
	bool onTap(i32 numTaps = 1);
	bool onDrop(observer_ptr<Glyph> pDroppedGlyph);

	void render(SDL_Renderer* pRenderer, const f32Point& rOffset, f32 scale, f32 alpha = 1.0f);

private:
	void _refreshLocalRectCache() const;

	mutable f32Rectangle _cachedLocalRect;
	mutable u64 _cachedRectRev = 0;
};

struct GlyphContainer
{
	std::string id;
	std::string name;
	observer_ptr<World> pWorld;
	PropertyDictionary props;
	std::vector<std::unique_ptr<Glyph>> glyphs;

	GlyphContainer(const std::string& rName, observer_ptr<World> pWorld) :
	    id(rName), name(rName), pWorld(pWorld)
	{
	}
	virtual ~GlyphContainer() = default;
	GlyphContainer(const GlyphContainer&) = nullfn;
	GlyphContainer& operator=(const GlyphContainer&) = nullfn;
	GlyphContainer(GlyphContainer&&) = nullfn;
	GlyphContainer& operator=(GlyphContainer&&) = nullfn;

	const std::string& getId() const { return id.empty() ? name : id; }
	void setId(const std::string& rId) { id = rId; }
	const std::string& getName() const { return name; }
	void setName(const std::string& rName) { name = rName; }
	observer_ptr<World> getWorld() const { return pWorld; }

	PropertyDictionary& getProps() { return props; }
	const PropertyDictionary& getProps() const { return props; }

	virtual f32Point getOrigin() const { return { 0.0f, 0.0f }; }

	const std::vector<std::unique_ptr<Glyph>>& getGlyphs() const { return glyphs; }
	std::vector<std::unique_ptr<Glyph>>& getGlyphs() { return glyphs; }
	std::vector<observer_ptr<Glyph>> getAllGlyphs() const
	{
		std::vector<observer_ptr<Glyph>> all;
		_collectGlyphsPreOrder(glyphs, all);
		return all;
	}

	void addGlyph(std::unique_ptr<Glyph> pGlyph)
	{
		if (pGlyph)
		{
			pGlyph->setParent(nullptr);
			pGlyph->setLocation(this);
			pGlyph->props.set("container", name);
			glyphs.push_back(std::move(pGlyph));
		}
	}

	observer_ptr<Glyph> findGlyph(const std::string& rName) const
	{
		observer_ptr<Glyph> retVal;
		if (!rName.empty())
		{
			std::vector<observer_ptr<Glyph>> all = getAllGlyphs();
			for (usize i = 0; i < all.size() && !retVal; ++i)
			{
				observer_ptr<Glyph> pGlyph = all[i];
				if (pGlyph && (pGlyph->getId() == rName || pGlyph->getName() == rName))
					retVal = pGlyph;
			}

			if (!retVal)
			{
				for (usize i = 0; i < all.size() && !retVal; ++i)
				{
					observer_ptr<Glyph> pGlyph = all[i];
					if (pGlyph && equalsIgnoreCase(pGlyph->getName(), rName))
						retVal = pGlyph;
				}
			}
		}
		return retVal;
	}

	std::unique_ptr<Glyph> removeGlyph(observer_ptr<Glyph> pTargetGlyph)
	{
		auto it = std::find_if(glyphs.begin(), glyphs.end(), [pTargetGlyph](const std::unique_ptr<Glyph>& pGlyph) { return pGlyph.get() == pTargetGlyph.get(); });

		std::unique_ptr<Glyph> taken;
		if (it != glyphs.end())
		{
			taken = std::move(*it);
			glyphs.erase(it);
			taken->setParent(nullptr);
			taken->setLocation(nullptr);
		}
		else
		{
			for (usize i = 0; i < glyphs.size() && !taken; ++i)
			{
				const auto& pGlyph = glyphs[i];
				if (pGlyph)
				{
					taken = pGlyph->removeChild(pTargetGlyph);
					if (taken)
						taken->setLocation(nullptr);
				}
			}
		}
		return taken;
	}

	void takeGlyph(observer_ptr<Glyph> pGlyph)
	{
		if (pGlyph)
		{
			observer_ptr<GlyphContainer> pOldContainer = pGlyph->getLocation();
			if (pOldContainer != this)
			{
				if (pOldContainer)
				{
					std::unique_ptr<Glyph> pPtr = pOldContainer->removeGlyph(pGlyph);
					if (pPtr)
						addGlyph(std::move(pPtr));
				}
			}
		}
	}

	bool reparentGlyph(observer_ptr<Glyph> pGlyph, observer_ptr<Glyph> pNewParent)
	{
		bool retVal = false;
		if (pGlyph && pGlyph != pNewParent)
		{
			bool invalidParent = pNewParent && pNewParent->isDescendantOf(pGlyph);
			bool alreadyParented = pGlyph->getParent() == pNewParent;
			if (!invalidParent && !alreadyParented)
			{
				f32Point savedWorldPos = pGlyph->getWorldPos();
				std::unique_ptr<Glyph> owned = removeGlyph(pGlyph);
				if (owned)
				{
					observer_ptr<Glyph> pMoved = owned.get();
					if (pNewParent)
						pNewParent->addChild(std::move(owned));
					else
						addGlyph(std::move(owned));

					pMoved->setWorldPos(savedWorldPos);
					retVal = true;
				}
			}
		}
		return retVal;
	}

	bool containsGlyph(observer_ptr<const Glyph> pTarget) const
	{
		bool retVal = false;
		if (pTarget)
		{
			std::vector<observer_ptr<Glyph>> all = getAllGlyphs();
			for (usize i = 0; i < all.size() && !retVal; ++i)
			{
				if (all[i].get() == pTarget.get())
					retVal = true;
			}
		}
		return retVal;
	}

	void revert()
	{
		props.revert();
		std::vector<observer_ptr<Glyph>> all = getAllGlyphs();
		for (observer_ptr<Glyph> pGlyph : all)
			if (pGlyph)
				pGlyph->props.revert();
		for (observer_ptr<Glyph> pGlyph : all)
			if (pGlyph)
				pGlyph->onPlace();
	}

protected:
	void _collectGlyphsPreOrder(const std::vector<std::unique_ptr<Glyph>>& rList, std::vector<observer_ptr<Glyph>>& rOut) const
	{
		for (const auto& pGlyph : rList)
			if (pGlyph)
			{
				rOut.push_back(pGlyph.get());
				_collectGlyphsPreOrder(pGlyph->getChildren(), rOut);
			}
	}
};
