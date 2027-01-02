#include "pch.hpp"

#include "Glyph.hpp"
#include "iqh.hpp"

Glyph::Glyph(const std::string& rName, observer_ptr<GlyphContainer> pLocation, const f32Point& rPos, const f32Size& rSize) :
    id(rName),
    name(rName),
    pLocation(pLocation)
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

void Glyph::setLocation(observer_ptr<GlyphContainer> pLoc)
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
				if (pChild && !taken)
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
				if (pChild->getId() == rName || pChild->getName() == rName)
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

void Glyph::_refreshLocalRectCache() const
{
	u64 rev = props.getRevision();
	if (_cachedRectRev != rev)
	{
		_cachedLocalRect.x = props.getFloat("x", 0.0f);
		_cachedLocalRect.y = props.getFloat("y", 0.0f);
		_cachedLocalRect.w = std::max(1.0f, props.getFloat("width", 48.0f));
		_cachedLocalRect.h = std::max(1.0f, props.getFloat("height", 48.0f));
		_cachedRectRev = rev;
	}
}

f32Point Glyph::getPos() const
{
	_refreshLocalRectCache();
	return { _cachedLocalRect.x, _cachedLocalRect.y };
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
	_refreshLocalRectCache();
	return _cachedLocalRect.w;
}

f32 Glyph::getHeight() const
{
	_refreshLocalRectCache();
	return _cachedLocalRect.h;
}

void Glyph::setSize(f32 w, f32 h)
{
	f32 clampedW = std::max(1.0f, w);
	f32 clampedH = std::max(1.0f, h);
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
		f32Point orgPos = getOrgPos();
		f32Point targetPos = orgPos;

		if (idx >= 0 && idx < (i32)dx.size() && idx < (i32)dy.size())
			targetPos = { orgPos.x + std::stof(dx[idx]), orgPos.y + std::stof(dy[idx]) };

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
					Audio::instance().playSfx(snd);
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
					Audio::instance().playSfx(snd);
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
					Audio::instance().playSfx(snd);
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
							Audio::instance().playSfx(snd);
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
					Audio::instance().playSfx(snd);
					pWorld->showNoteBubble(this, notes);
					retVal = true;
				}
			}

			if (!retVal)
			{ // 6. Tap sound fallback
				std::string tapSnd = props.get("soundTap");
				if (!retVal && !tapSnd.empty())
					AudioEngine::instance().playSfx(tapSnd);
				Audio::instance().playSfx(tapSnd);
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
					observer_ptr<GlyphContainer> pOldLoc = pDroppedGlyph->getLocation();
					pDroppedGlyph->setLocation(nullptr);
					if (pOldLoc)
						pOldLoc->removeGlyph(pDroppedGlyph);
					onTap(1);
				}
				retVal = true;
			}
		}
	}
	return retVal;
}

void Glyph::render(SDL_Renderer* pRenderer, const f32Point& rOffset, f32 scale, f32 alpha)
{
	if (!isHidden())
	{
		f32Rectangle b = getBounds();
		f32Rectangle dst((b.x + rOffset.x) * scale, (b.y + rOffset.y) * scale, b.w * scale, b.h * scale);
		if (isDrawBackground())
			GlyphCache::instance().renderBlankBackground(dst, alpha);
		GlyphCache::instance().renderGlyph(getActiveGlyph(), dst, getRotation(), isFlipHoriz(), isFlipVert(), alpha, props.get("tint"));
		for (const auto& pChild : children)
		{
			if (pChild)
				pChild->render(pRenderer, rOffset, scale, alpha);
		}
	}
}
