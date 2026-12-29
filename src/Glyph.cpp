#include "Glyph.hpp"
#include "iqh.hpp"

Glyph::Glyph(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos, const f32Size& rSize) :
    id(rName),
    name(rName),
    pLocation(pLocation),
    bounds(rPos, rSize)
{
	props.setOrg("name", rName);
	props.setOrg("x", fmt::format("{}", rPos.x));
	props.setOrg("y", fmt::format("{}", rPos.y));
	props.setOrg("width", fmt::format("{}", rSize.width));
	props.setOrg("height", fmt::format("{}", rSize.height));
	if (pLocation)
	{
		props.setOrg("container", pLocation->getName());
		props.setOrg("location", pLocation->getName());
	}
}

void Glyph::setLocation(observer_ptr<Location> pLoc)
{
	pLocation = pLoc;
	for (const auto& pChild : children)
	{
		if (pChild)
			pChild->setLocation(pLoc);
	}
}

void Glyph::addChild(std::unique_ptr<Glyph> pChild)
{
	if (pChild)
	{
		pChild->setParent(this);
		pChild->setLocation(pLocation);
		pChild->props.set("container", name);
		children.push_back(std::move(pChild));
	}
}

std::unique_ptr<Glyph> Glyph::removeChild(observer_ptr<Glyph> pTarget)
{
	std::unique_ptr<Glyph> taken;
	if (pTarget)
	{
		auto it = std::find_if(children.begin(), children.end(),
		    [pTarget](const std::unique_ptr<Glyph>& pChild) { return pChild.get() == pTarget.get(); });
		if (it != children.end())
		{
			taken = std::move(*it);
			children.erase(it);
			taken->setParent(nullptr);
		}
		else
		{
			for (const auto& pChild : children)
			{
				if (pChild)
				{
					taken = pChild->removeChild(pTarget);
				}
			}
		}
	}
	return taken;
}

observer_ptr<Glyph> Glyph::findChild(const std::string& rName) const
{
	observer_ptr<Glyph> retVal;
	if (!rName.empty())
	{
		for (usize i = 0; i < children.size() && !retVal; ++i)
		{
			const auto& pChild = children[i];
			if (pChild)
			{
				if (pChild->getName() == rName)
				{
					retVal = pChild.get();
				}
				else
				{
					retVal = pChild->findChild(rName);
				}
			}
		}
	}
	return retVal;
}

bool Glyph::isDescendantOf(observer_ptr<Glyph> pAncestor) const
{
	bool retVal = false;
	observer_ptr<Glyph> curr = pParent;
	while (curr && !retVal)
	{
		if (curr.get() == pAncestor.get())
		{
			retVal = true;
		}
		if (!retVal)
			curr = curr->getParent();
	}
	return retVal;
}

f32Point Glyph::getPos() const
{
	return { props.getFloat("x", bounds.x), props.getFloat("y", bounds.y) };
}

void Glyph::setPos(const f32Point& rPos)
{
	props.setFloat("x", rPos.x);
	props.setFloat("y", rPos.y);
}

f32Point Glyph::getWorldPos() const
{
	f32Point parentWorld(0.0f, 0.0f);
	if (pParent)
		parentWorld = pParent->getWorldPos();
	else if (pLocation)
		parentWorld = pLocation->getOrigin();
	return parentWorld + getPos();
}

void Glyph::setWorldPos(const f32Point& rWorldPos)
{
	f32Point parentWorld(0.0f, 0.0f);
	if (pParent)
		parentWorld = pParent->getWorldPos();
	else if (pLocation)
		parentWorld = pLocation->getOrigin();
	setPos(rWorldPos - parentWorld);
}

void Glyph::animateTo(const f32Point& rTarget, f32 duration, const std::string& rEasing)
{
	AnimationManager::instance().animate(observer_ptr<Glyph>(this), rTarget, duration, rEasing);
}

f32 Glyph::getWidth() const
{
	return std::max(1.0f, props.getFloat("width", bounds.w));
}

f32 Glyph::getHeight() const
{
	return std::max(1.0f, props.getFloat("height", bounds.h));
}

void Glyph::setSize(f32 w, f32 h)
{
	f32 clampedW = std::max(1.0f, w);
	f32 clampedH = std::max(1.0f, h);
	bounds.w = clampedW;
	bounds.h = clampedH;
	props.setFloat("width", clampedW);
	props.setFloat("height", clampedH);
}

f32Rectangle Glyph::getBounds() const
{
	f32Point p = getWorldPos();
	f32 w = getWidth();
	f32 h = getHeight();
	return { p.x - w * 0.5f, p.y - h * 0.5f, w, h };
}

bool Glyph::isHidden() const
{
	return !props.getBool("visible", true);
}

void Glyph::setHidden(bool hidden)
{
	props.setBool("visible", !hidden);
}

bool Glyph::isDraggable() const
{
	return props.getBool("draggable", false);
}

bool Glyph::isDrawBackground() const
{
	return props.getBool("drawBackground", true);
}

std::string Glyph::getActiveGlyph() const
{
	std::string retVal = props.has("glyph") ? props.get("glyph") : name;

	if (props.getBool("revealed", false))
	{
		if (props.has("glyphRevealed"))
			retVal = props.get("glyphRevealed");
	}
	else if (props.getBool("toggled", false))
	{
		if (props.has("glyphToggled"))
			retVal = props.get("glyphToggled");
		else
			retVal = name + "Toggled";
	}

	return retVal;
}

f32 Glyph::getRotation() const
{
	return props.getFloat("glyphRotation", 0.0f);
}

bool Glyph::isFlipHoriz() const
{
	return props.getBool("glyphFlipHoriz", false);
}

bool Glyph::isFlipVert() const
{
	return props.getBool("glyphFlipVert", false);
}

void Glyph::onPlace()
{
	// Check position offsets from mover (moveDeltaX / moveDeltaY)
	std::vector<std::string> dx = props.getList("moveDeltaX");
	std::vector<std::string> dy = props.getList("moveDeltaY");
	if (!dx.empty() && !dy.empty())
	{
		i32 idx = props.getInt("moveIndex", -1);
		f32 duration = props.getFloat("moveTime", 0.0f);
		std::string easing = props.get("moveEasing", "linear");
		f32Point targetPos = bounds.getPosition();

		if (idx >= 0 && idx < (i32)dx.size() && idx < (i32)dy.size())
			targetPos = { bounds.x + std::stof(dx[idx]), bounds.y + std::stof(dy[idx]) };

		if (duration > 0.0f)
			animateTo(targetPos, duration, easing);
		else
			setPos(targetPos);
	}
}

bool Glyph::onTap(i32 numTaps)
{
	bool retVal = false;
	if (!isHidden() && pLocation)
	{
		observer_ptr<World> pWorld = pLocation->getWorld();
		if (pWorld)
		{
			if (!retVal && props.has("onTap") && pLocation && pLocation->getWorld())
			{
				retVal = CommandRegistry::instance().execute(props.get("onTap"), *pLocation->getWorld(), *this, numTaps);
			}

			if (!retVal && props.has("loadWorld") && pLocation && pLocation->getWorld())
			{
				pLocation->getWorld()->pendingWorldLoad = props.get("loadWorld");
				retVal = true;
			}

			if (!retVal && props.has("relocaterDest"))
			{ // 1. Relocater check (change location within current game)
				bool canRelocate = true;
				if (props.getBool("toggle", false))
					canRelocate = props.getBool("toggled", false);

				if (canRelocate)
				{
					std::string dest = props.get("relocaterDest");
					float time = props.getFloat("relocaterDestTime", 0.75f);
					std::string easing = props.get("relocaterDestEasing", "linear");
					std::string snd = props.get("soundRelocate");
					if (!snd.empty())
						AudioEngine::instance().playSfx(snd);
					pWorld->changeLocation(dest, time, easing);
					retVal = true;
				}
			}

			if (!retVal)
			{ // 2. Relocater Map check (switch to different game/map)
				if (props.has("relocaterMap"))
				{
					std::string mapName = props.get("relocaterMap");
					float time = props.getFloat("relocaterMapTime", 0.75f);
					std::string easing = props.get("relocaterMapEasing", "linear");
					std::string snd = props.get("soundRelocateMap");
					if (!snd.empty())
						AudioEngine::instance().playSfx(snd);
					pWorld->switchGame(mapName, time, easing);
					retVal = true;
				}
			}

			if (!retVal)
			{ // 3. Mover check
				std::vector<std::string> dx = props.getList("moveDeltaX");
				std::vector<std::string> dy = props.getList("moveDeltaY");
				if (!dx.empty() && !dy.empty())
				{
					i32 maxSteps = std::min((i32)dx.size(), (i32)dy.size());
					i32 curIdx = props.getInt("moveIndex", -1) + 1;
					if (curIdx >= maxSteps)
						props.setInt("moveIndex", -1);
					else
						props.setInt("moveIndex", curIdx);

					std::string snd = props.get("soundMove");
					if (!snd.empty())
						AudioEngine::instance().playSfx(snd);
					onPlace();
					retVal = true;
				}
			}

			if (!retVal)
			{ // 4. Toggle check
				if (props.getBool("toggle", false))
				{
					bool canToggle = true;
					if (props.has("toggleTrigger") && !props.getBool("toggleTriggered", false))
						canToggle = false;

					if (canToggle)
					{
						bool loop = props.getBool("toggleLoop", true);
						if (!props.getBool("toggled", false) || loop)
						{
							props.flipBool("toggled", false);
							std::string snd = props.get("soundToggle");
							if (!snd.empty())
								AudioEngine::instance().playSfx(snd);
							onPlace();
							retVal = true;
						}
					}
				}
			}

			if (!retVal)
			{ // 5. Notes / Dialogue check
				std::string noteSuffix = props.getBool("toggled", false) ? "Toggled" : "";
				std::vector<std::string> notes = props.getList("note" + noteSuffix);
				if (!notes.empty())
				{
					std::string snd = props.get("soundNote" + noteSuffix);
					if (!snd.empty())
						AudioEngine::instance().playSfx(snd);
					pWorld->showNoteBubble(this, notes);
					retVal = true;
				}
			}

			if (!retVal)
			{ // 6. Tap sound fallback
				std::string tapSnd = props.get("soundTap");
				if (!retVal && !tapSnd.empty())
					AudioEngine::instance().playSfx(tapSnd);
			}
		}
	}

	return retVal;
}

bool Glyph::onDrop(observer_ptr<Glyph> pDroppedGlyph)
{
	bool retVal = false;
	bool canProcessDrop = pDroppedGlyph && (pDroppedGlyph != this) && pLocation;

	if (canProcessDrop && props.has("onDrop") && pLocation->getWorld())
	{
		retVal = CommandRegistry::instance().execute(props.get("onDrop"), *pLocation->getWorld(), *this, 1, pDroppedGlyph);
	}

	if (!retVal && canProcessDrop)
	{
		std::vector<std::string> toggleTriggers = props.getList("toggleTrigger");
		for (uindex i = 0; i < toggleTriggers.size(); ++i)
		{
			const auto& trig = toggleTriggers[i];
			if (pDroppedGlyph->getName() == trig)
			{
				props.setBool("toggleTriggered", true);
				bool keepDroppedGlyph = props.getBool("toggleTriggerKeep", false);
				if (keepDroppedGlyph)
				{
					pLocation->takeGlyph(pDroppedGlyph);
					pLocation->reparentGlyph(pDroppedGlyph, this);
					pDroppedGlyph->setWorldPos(getWorldPos());
					pDroppedGlyph->setHidden(true);
					pDroppedGlyph->props.set("container", getName());
					pDroppedGlyph->props.set("location", pLocation->getName());
					props.setBool("toggled", true);
					onPlace();
				}
				else
				{
					pDroppedGlyph->setHidden(true);
					pDroppedGlyph->props.set("container", "consumed");
					pDroppedGlyph->props.set("location", "");
					if (pDroppedGlyph->getLocation())
						pDroppedGlyph->getLocation()->removeGlyph(pDroppedGlyph);
					pDroppedGlyph->setLocation(nullptr);
					onTap(1);
				}
				retVal = true;
			}
		}
	}
	return retVal;
}

void Glyph::render(SDL_Renderer* pRenderer, f32 alpha)
{
	if (!isHidden())
	{
		Rectangle bounds = getBounds();
		if (isDrawBackground())
			Glyph::renderCachedBlankBackground(bounds, alpha);
		Glyph::renderCachedGlyph(getActiveGlyph(), bounds, getRotation(), isFlipHoriz(), isFlipVert(), alpha, props.get("tint"));
	}
}

void Glyph::render(SDL_Renderer* pRenderer, const f32Point& rOffset, f32 scale, f32 alpha)
{
	if (!isHidden())
	{
		f32Point wp = getWorldPos();
		f32Rectangle dst((wp.x + rOffset.x) * scale, (wp.y + rOffset.y) * scale, getWidth() * scale, getHeight() * scale);
		if (isDrawBackground())
			Glyph::renderCachedBlankBackground(dst, alpha);
		Glyph::renderCachedGlyph(getActiveGlyph(), dst, getRotation(), isFlipHoriz(), isFlipVert(), alpha, props.get("tint"));
		for (const auto& pChild : children)
		{
			if (pChild)
				pChild->render(pRenderer, rOffset, scale, alpha);
		}
	}
}

std::string Glyph::resolveCachePath(const std::string& rGlyphName)
{
	std::string retVal;
	if (!rGlyphName.empty())
	{
		std::vector<std::string> exts = { ".svg", ".png" };
		bool isDefaultGame = sCacheCurrentGame.empty() || sCacheCurrentGame == "_default";

		if (!isDefaultGame && !sCacheGameAssetsRoot.empty())
		{
			for (const std::string& rExt : exts)
			{
				std::filesystem::path path = std::filesystem::path(sCacheGameAssetsRoot) / sCacheCurrentGame / "images" / (rGlyphName + rExt);
				if (retVal.empty() && std::filesystem::exists(path))
					retVal = path.string();
			}
		}

		for (const std::string& rExt : exts)
		{
			std::filesystem::path path = std::filesystem::path(sCacheImagesDir) / (rGlyphName + rExt);
			if (retVal.empty() && std::filesystem::exists(path))
				retVal = path.string();
		}

		if (retVal.empty())
		{
			std::filesystem::path direct = std::filesystem::path(sCacheImagesDir) / rGlyphName;
			if (std::filesystem::exists(direct))
				retVal = direct.string();
		}

		if (retVal.empty() && FontAwesome::iconMap.find(rGlyphName) != FontAwesome::iconMap.end())
			retVal = "fontawesome:" + rGlyphName;
	}
	return retVal;
}

bool Glyph::initCache(SDL_Renderer* pRenderer, const std::string& rImagesDir)
{
	sCacheRenderer = observer_ptr<SDL_Renderer>(pRenderer);
	sCacheImagesDir = rImagesDir;

	std::filesystem::path fontsDir = std::filesystem::path(rImagesDir).parent_path() / "fonts";
	std::vector<std::string> fontNames = { "FontAwesome-Regular.ttf", "FontAwesome-Regular.otf" };
	for (usize fontIndex = 0; fontIndex < fontNames.size() && !sCacheFontAwesomeFont; ++fontIndex)
	{
		const std::string& rFontName = fontNames[fontIndex];
		std::filesystem::path fontPath = fontsDir / rFontName;
		if (std::filesystem::exists(fontPath))
		{
			TTF_Init();
			sCacheFontAwesomeFont = TTF_OpenFont(fontPath.string().c_str(), 48);
			if (sCacheFontAwesomeFont)
				std::cout << "[Glyph] Loaded FontAwesome font: " << fontPath.string() << std::endl;
		}
	}
	return true;
}

void Glyph::shutdownCache()
{
	clearCache();
	sCacheRenderer = nullptr;
	if (sCacheFontAwesomeFont)
	{
		TTF_CloseFont(sCacheFontAwesomeFont.get());
		sCacheFontAwesomeFont = nullptr;
	}
	TTF_Quit();
}

void Glyph::setCacheImagesDir(const std::string& rDir)
{
	if (sCacheImagesDir != rDir)
	{
		clearCache();
		sCacheImagesDir = rDir;
	}
}

void Glyph::setCacheGameAssetsRoot(const std::string& rRoot)
{
	sCacheGameAssetsRoot = rRoot;
}

void Glyph::setCacheCurrentGame(const std::string& rGame)
{
	sCacheCurrentGame = rGame;
	clearCache();
}

std::string Glyph::getCacheImagesDir()
{
	return sCacheImagesDir;
}

void Glyph::clearCache()
{
	for (auto& [name, pTexture] : sCacheTextures)
		if (pTexture)
			SDL_DestroyTexture(pTexture.get());
	sCacheTextures.clear();
}

bool Glyph::isFromFontAwesome(const std::string& rGlyphName)
{
	return FontAwesome::iconMap.find(rGlyphName) != FontAwesome::iconMap.end();
}

observer_ptr<SDL_Texture> Glyph::renderCacheFontAwesomeGlyph(const std::string& rGlyphName, i32 size)
{
	observer_ptr<SDL_Texture> retVal;
	if (sCacheFontAwesomeFont && sCacheRenderer)
	{
		auto it = FontAwesome::iconMap.find(rGlyphName);
		if (it != FontAwesome::iconMap.end())
		{
			observer_ptr<SDL_Surface> pSurface(TTF_RenderGlyph_Blended(sCacheFontAwesomeFont.get(), it->second, SDL_Color{ 0, 0, 0, 255 }));
			if (pSurface)
			{
				retVal = SDL_CreateTextureFromSurface(sCacheRenderer.get(), pSurface.get());
				SDL_DestroySurface(pSurface.get());
			}
		}
	}
	return retVal;
}

observer_ptr<SDL_Texture> Glyph::getCachedTexture(const std::string& rGlyphName, i32 targetW, i32 targetH, const std::string& rTintHex)
{
	observer_ptr<SDL_Texture> retVal;
	if (sCacheRenderer && !rGlyphName.empty())
	{
		i32 bucketW = (targetW > 0) ? std::max(64, ((targetW + 31) / 32) * 32) : 0;
		i32 bucketH = (targetH > 0) ? std::max(64, ((targetH + 31) / 32) * 32) : 0;
		std::string path = resolveCachePath(rGlyphName);
		bool isSvg = (path.size() >= 4 && path.compare(path.size() - 4, 4, ".svg") == 0);
		std::string cacheKey = (isSvg && bucketW > 0 && bucketH > 0) ? fmt::format("{}@{}x{}", rGlyphName, bucketW, bucketH) : rGlyphName;
		if (!rTintHex.empty() && !isFromFontAwesome(rGlyphName))
			cacheKey += "@" + rTintHex;

		auto it = sCacheTextures.find(cacheKey);
		if (it != sCacheTextures.end())
		{
			retVal = it->second;
		}
		else
		{
			auto applyTintToSurface = [&](SDL_Surface* pSurf) {
				if (pSurf && !rTintHex.empty())
				{
					Color tint = Color::fromHex(rTintHex);
					SDL_Surface* pRgba = (pSurf->format == SDL_PIXELFORMAT_RGBA32) ? pSurf : SDL_ConvertSurface(pSurf, SDL_PIXELFORMAT_RGBA32);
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
						retVal = SDL_CreateTextureFromSurface(sCacheRenderer.get(), pRgba);
						if (pRgba != pSurf)
							SDL_DestroySurface(pRgba);
					}
				}
				else if (pSurf)
				{
					retVal = SDL_CreateTextureFromSurface(sCacheRenderer.get(), pSurf);
				}
			};

			if (!path.empty() && path.rfind("fontawesome:", 0) == 0)
			{
				retVal = renderCacheFontAwesomeGlyph(rGlyphName);
			}
			else if (!path.empty() && isSvg)
			{
				auto doc = lunasvg::Document::loadFromFile(path);
				if (doc)
				{
					i32 renderW = (bucketW > 0) ? bucketW : std::max(64, static_cast<i32>(doc->width()));
					i32 renderH = (bucketH > 0) ? bucketH : std::max(64, static_cast<i32>(doc->height()));
					lunasvg::Bitmap bitmap = doc->renderToBitmap(renderW, renderH);
					if (!bitmap.isNull())
					{
						bitmap.convertToRGBA();
						observer_ptr<SDL_Surface> pSurface(SDL_CreateSurfaceFrom(
						    static_cast<int>(bitmap.width()),
						    static_cast<int>(bitmap.height()),
						    SDL_PIXELFORMAT_RGBA32,
						    bitmap.data(),
						    static_cast<int>(bitmap.stride())));
						if (pSurface)
						{
							applyTintToSurface(pSurface.get());
							SDL_DestroySurface(pSurface.get());
						}
					}
				}
			}
			else if (!path.empty())
			{
				observer_ptr<SDL_Surface> pSurface(SDL_LoadPNG(path.c_str()));
				if (pSurface)
				{
					applyTintToSurface(pSurface.get());
					SDL_DestroySurface(pSurface.get());
				}
			}
			sCacheTextures[cacheKey] = retVal;
		}
	}
	return retVal;
}

std::vector<std::string> Glyph::getAllCacheGlyphs()
{
	std::vector<std::string> retVal;
	if (std::filesystem::exists(sCacheImagesDir))
	{
		for (const auto& rEntry : std::filesystem::directory_iterator(sCacheImagesDir))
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

void Glyph::renderCachedBlankBackground(const f32Rectangle& rDst, f32 alpha)
{
	observer_ptr<SDL_Texture> pTexture = getCachedTexture("_blank");
	if (pTexture)
	{
		SDL_SetTextureAlphaModFloat(pTexture.get(), alpha);
		SDL_FRect dest = { rDst.x, rDst.y, rDst.w, rDst.h };
		SDL_RenderTexture(sCacheRenderer.get(), pTexture.get(), nullptr, &dest);
	}
	else
	{
		SDL_SetRenderDrawColor(sCacheRenderer.get(), 180, 180, 180, (Uint8)(alpha * 200.0f));
		SDL_FRect dest = { rDst.x, rDst.y, rDst.w, rDst.h };
		SDL_RenderFillRect(sCacheRenderer.get(), &dest);
	}
}

void Glyph::renderCachedGlyph(const std::string& rGlyphName, const f32Rectangle& rDst, f32 rotation, bool flipH, bool flipV, f32 alpha, const std::string& rTintHex)
{
	if (!rGlyphName.empty() && rGlyphName != "blank" && rGlyphName != "_blank_ignore")
	{
		observer_ptr<SDL_Texture> pTexture = getCachedTexture(rGlyphName, static_cast<i32>(rDst.w), static_cast<i32>(rDst.h), rTintHex);
		if (pTexture)
		{
			f32 finalAlpha = alpha;
			if (isFromFontAwesome(rGlyphName) && !rTintHex.empty())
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
			if (isFromFontAwesome(rGlyphName))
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
				SDL_RenderTextureRotated(sCacheRenderer.get(), pTexture.get(), nullptr, &dest, (double)rotation, nullptr, flip);
			else
				SDL_RenderTexture(sCacheRenderer.get(), pTexture.get(), nullptr, &dest);
		}
		else
		{
			SDL_SetRenderDrawColor(sCacheRenderer.get(), 100, 150, 200, (Uint8)(alpha * 255.0f));
			SDL_FRect dest = { rDst.x, rDst.y, rDst.w, rDst.h };
			SDL_RenderFillRect(sCacheRenderer.get(), &dest);
			SDL_SetRenderDrawColor(sCacheRenderer.get(), 255, 255, 255, (Uint8)(alpha * 255.0f));
			SDL_RenderRect(sCacheRenderer.get(), &dest);
		}
	}
}
