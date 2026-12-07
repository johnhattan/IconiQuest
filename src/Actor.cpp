#include "Actor.hpp"
#include "Commands.hpp"
#include "Animation.hpp"
#include "AudioEngine.hpp"
#include "GlyphCache.hpp"
#include "Location.hpp"
#include "World.hpp"
#include "pch.hpp"

Actor::Actor(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos, const f32Size& rSize) :
	id(rName),
	name(rName),
    pLocation(pLocation),
    bounds(rPos, rSize)
{
	props.setOrg("name", rName);
	props.setOrg("x", std::to_string(rPos.x));
	props.setOrg("y", std::to_string(rPos.y));
	props.setOrg("width", std::to_string(rSize.width));
	props.setOrg("height", std::to_string(rSize.height));
	if (pLocation)
	{
		props.setOrg("container", pLocation->getName());
		props.setOrg("location", pLocation->getName());
	}
}

void Actor::setLocation(observer_ptr<Location> pLoc)
{
	pLocation = pLoc;
	for (const auto& pChild : children)
	{
		if (pChild)
			pChild->setLocation(pLoc);
	}
}

void Actor::addChild(std::unique_ptr<Actor> pChild)
{
	if (pChild)
	{
		pChild->setParent(this);
		pChild->setLocation(pLocation);
		pChild->props.set("container", name);
		children.push_back(std::move(pChild));
	}
}

std::unique_ptr<Actor> Actor::removeChild(observer_ptr<Actor> pTarget)
{
	std::unique_ptr<Actor> taken;
	if (pTarget)
	{
		auto it = std::find_if(children.begin(), children.end(),
		    [pTarget](const std::unique_ptr<Actor>& pChild) { return pChild.get() == pTarget.get(); });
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
					if (taken)
						break;
				}
			}
		}
	}
	return taken;
}

observer_ptr<Actor> Actor::findChild(const std::string& rName) const
{
	observer_ptr<Actor> retVal;
	if (!rName.empty())
	{
		for (const auto& pChild : children)
		{
			if (pChild)
			{
				if (pChild->getName() == rName)
				{
					retVal = pChild.get();
					break;
				}
				retVal = pChild->findChild(rName);
				if (retVal)
					break;
			}
		}
	}
	return retVal;
}

bool Actor::isDescendantOf(observer_ptr<Actor> pAncestor) const
{
	bool retVal = false;
	observer_ptr<Actor> curr = pParent;
	while (curr)
	{
		if (curr.get() == pAncestor.get())
		{
			retVal = true;
			break;
		}
		curr = curr->getParent();
	}
	return retVal;
}

f32Point Actor::getPos() const
{
	return { props.getFloat("x", bounds.x), props.getFloat("y", bounds.y) };
}

void Actor::setPos(const f32Point& rPos)
{
	props.setFloat("x", rPos.x);
	props.setFloat("y", rPos.y);
}

f32Point Actor::getWorldPos() const
{
	f32Point parentWorld(0.0f, 0.0f);
	if (pParent)
		parentWorld = pParent->getWorldPos();
	else if (pLocation)
		parentWorld = pLocation->getOrigin();
	return parentWorld + getPos();
}

void Actor::setWorldPos(const f32Point& rWorldPos)
{
	f32Point parentWorld(0.0f, 0.0f);
	if (pParent)
		parentWorld = pParent->getWorldPos();
	else if (pLocation)
		parentWorld = pLocation->getOrigin();
	setPos(rWorldPos - parentWorld);
}

void Actor::animateTo(const f32Point& rTarget, f32 duration, const std::string& rEasing)
{
	AnimationManager::instance().animate(observer_ptr<Actor>(this), rTarget, duration, rEasing);
}

f32 Actor::getWidth() const
{
	return std::max(1.0f, props.getFloat("width", bounds.w));
}

f32 Actor::getHeight() const
{
	return std::max(1.0f, props.getFloat("height", bounds.h));
}

void Actor::setSize(f32 w, f32 h)
{
	f32 clampedW = std::max(1.0f, w);
	f32 clampedH = std::max(1.0f, h);
	bounds.w = clampedW;
	bounds.h = clampedH;
	props.setFloat("width", clampedW);
	props.setFloat("height", clampedH);
}

f32Rectangle Actor::getBounds() const
{
	f32Point p = getWorldPos();
	f32 w = getWidth();
	f32 h = getHeight();
	return { p.x - w * 0.5f, p.y - h * 0.5f, w, h };
}

bool Actor::isHidden() const
{
	bool retVal = false;
	if (props.has("hiddenUnlessActor"))
	{
		std::string required = props.get("hiddenUnlessActor");
		if (pLocation && !pLocation->findActor(required))
			retVal = true;
	}
	return retVal || !props.getBool("visible", true);
}

void Actor::setHidden(bool hidden)
{
	props.setBool("visible", !hidden);
}

bool Actor::isDraggable() const
{
	return props.getBool("item", false) || props.getBool("draggable", false);
}

bool Actor::isDrawBackground() const
{
	return props.getBool("drawBackground", true);
}

std::string Actor::getActiveGlyph() const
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

static bool iequals(const std::string& a, const std::string& b)
{
	bool retVal = true;
	if (a.size() != b.size())
		retVal = false;
	else
	{
		for (uindex i = 0; (i < a.size()) && retVal; ++i)
			if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
				retVal = false;
	}
	return retVal;
}

std::vector<std::string> Actor::getRevealActors() const
{
	return props.getList("revealActor");
}

std::vector<std::string> Actor::getRevealActorsSync() const
{
	return props.getList("revealActorSync");
}

std::vector<std::string> Actor::getAllRevealTargets() const
{
	std::vector<std::string> all = getRevealActors();
	std::vector<std::string> sync = getRevealActorsSync();
	all.insert(all.end(), sync.begin(), sync.end());
	return all;
}

bool Actor::isRevealer() const
{
	return !getAllRevealTargets().empty();
}

f32 Actor::getRotation() const
{
	return props.getFloat("glyphRotation", 0.0f);
}

bool Actor::isFlipHoriz() const
{
	return props.getBool("glyphFlipHoriz", false);
}

bool Actor::isFlipVert() const
{
	return props.getBool("glyphFlipVert", false);
}

void Actor::onPlace()
{ // 1. Reveal targets update
	std::vector<std::string> allReveals = getAllRevealTargets();
	if (!allReveals.empty() && pLocation)
	{
		float xDelta = props.getFloat("revealDeltaX", 0.0f);
		float yDelta = props.getFloat("revealDeltaY", 0.0f);
		bool revealerHide = props.getBool("revealerHide", false);

		bool anyRevealed = false;

		for (const auto& targetName : allReveals)
		{
			bool isRev = props.getBool(targetName + "Revealed", false);
			if (isRev)
				anyRevealed = true;

			// Check if all revealers in this location targeting targetName have revealed it
			bool isAllRevealed = true;
			std::vector<observer_ptr<Actor>> actors = pLocation->getAllActors();
			for (uindex i = 0; (i < actors.size()) && isAllRevealed; ++i)
			{
				observer_ptr<Actor> otherActor = actors[i];
				if (otherActor)
				{
					const auto& otherTargets = otherActor->getAllRevealTargets();
					for (uindex j = 0; (j < otherTargets.size()) && isAllRevealed; ++j)
					{
						const auto& otherTarget = otherTargets[j];
						if (iequals(otherTarget, targetName))
						{
							if (!otherActor->props.getBool(otherTarget + "Revealed", false))
								isAllRevealed = false;
						}
					}
				}
			}

			observer_ptr<Actor> pTarget = pLocation->findActor(targetName);
			if (pTarget)
			{
				observer_ptr<World> world = pLocation->getWorld();
				if (!world || !world->isItemInInventory(pTarget.get()))
				{
					pTarget->setHidden(!isAllRevealed);
					if (isAllRevealed)
					{
						f32 parentDeltaX = pTarget->props.getFloat("parentRevealDeltaX", 0.0f);
						f32 parentDeltaY = pTarget->props.getFloat("parentRevealDeltaY", 0.0f);
						if (pTarget->props.has("parentRevealDeltaX") || pTarget->props.has("parentRevealDeltaY"))
						{
							f32Point revealedPos = getWorldPos() + f32Point(parentDeltaX, parentDeltaY);
							pTarget->setWorldPos(revealedPos);
						}
					}
				}
			}
		}

		// Apply revealer motion (revealDeltaX / revealDeltaY)
		if (xDelta != 0.0f || yDelta != 0.0f)
		{
			f32Point targetPos = anyRevealed ? f32Point{ bounds.x + xDelta, bounds.y + yDelta } : bounds.getPosition();
			f32 revealTime = props.getFloat("revealTime", 0.0f);
			std::string revealEasing = props.get("revealEasing", "linear");

			if (revealTime > 0.0f)
				animateTo(targetPos, revealTime, revealEasing);
			else
				setPos(targetPos);
		}

		// Apply revealerHide
		if (revealerHide)
			setHidden(anyRevealed);

		props.setBool("revealed", anyRevealed); // Mark revealer itself as revealed for glyphRevealed
	}

	// 2. Check position offsets from mover (moveDeltaX / moveDeltaY)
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

bool Actor::onTap(i32 numTaps)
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
			{ // 3. Revealer check
				std::vector<std::string> reveals = getRevealActors();
				std::vector<std::string> revealsSync = getRevealActorsSync();
				if (!reveals.empty() || !revealsSync.empty())
				{
					std::string trigger = props.get("revealTrigger");
					bool canReveal = trigger.empty() || props.getBool("revealTriggered", false);

					if (canReveal)
					{
						bool changed = false;
						if (props.getBool("toggleReveal", false))
						{
							for (const auto& targetName : reveals)
							{
								std::string key = targetName + "Revealed";
								bool currentlyRevealed = props.getBool(key, false);
								props.setBool(key, !currentlyRevealed);
								props.setBool("toggled", !currentlyRevealed);
								changed = true;
							}
						}
						else
						{ // Non-sync: reveals all listed actors
							bool revealLoop = props.getBool("revealLoop", true);
							if (!reveals.empty())
							{
								for (const auto& targetName : reveals)
								{
									std::string key = targetName + "Revealed";
									bool cur = props.getBool(key, false);
									if (!cur || revealLoop)
									{
										props.flipBool(key, false);
										props.setBool("toggled", props.getBool(key, false));
										changed = true;
									}
								}
							}

							// Sync reveals
							if (!revealsSync.empty())
							{
								if (revealLoop)
								{
									bool stateFirst = props.getBool(revealsSync[0] + "Revealed", false);
									for (uindex i = 1; i < revealsSync.size() && !changed; ++i)
									{
										const auto& targetName = revealsSync[i];
										if (props.getBool(targetName + "Revealed", false) != stateFirst)
										{
											props.flipBool(targetName + "Revealed", false);
											changed = true;
										}
									}
									if (!changed)
									{
										props.flipBool(revealsSync[0] + "Revealed", false);
										changed = true;
									}
								}
								else
								{
									for (uindex i = 0; i < revealsSync.size() && !changed; ++i)
									{
										const auto& targetName = revealsSync[i];
										if (!props.getBool(targetName + "Revealed", false))
										{
											props.setBool(targetName + "Revealed", true);
											changed = true;
										}
									}
								}
							}
						}

						if (changed)
						{
							std::string snd = props.get("soundReveal");
							if (!snd.empty())
								AudioEngine::instance().playSfx(snd);
							bool anyTargetRevealed = false;
							for (const auto& targetName : reveals)
								if (props.getBool(targetName + "Revealed", false))
									anyTargetRevealed = true;
							props.setBool("revealed", anyTargetRevealed);
							onPlace();
							retVal = true;
						}
					}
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

bool Actor::onDrop(observer_ptr<Actor> pDroppedActor)
{
	bool retVal = false;
	if (pDroppedActor && (pDroppedActor != this) && pLocation)
	{
		std::string trigger = props.get("revealTrigger");
		if (!trigger.empty() && pDroppedActor->getName() == trigger)
		{
			props.setBool("revealTriggered", true);
			bool keepDroppedActor = props.getBool("revealTriggerKeep", false);
			if (keepDroppedActor)
			{
				observer_ptr<Location> pOldLocation = pDroppedActor->getLocation();
				pLocation->takeActor(pDroppedActor);
				pDroppedActor->setPos(getPos());
				pDroppedActor->setHidden(true);
				pDroppedActor->props.set("container", getName());
				pDroppedActor->props.set("location", pLocation->getName());
				props.setBool(pDroppedActor->getName() + "Revealed", false);
				props.setBool("toggled", true);
				for (const std::string& rTargetName : pDroppedActor->getAllRevealTargets())
				{
					observer_ptr<Actor> pTarget = pOldLocation ? pOldLocation->findActor(rTargetName) : nullptr;
					if (pTarget)
					{
						pLocation->takeActor(pTarget);
						f32Point parentPos = pDroppedActor->getPos();
						f32 targetDeltaX = pDroppedActor->props.getFloat("revealTargetDeltaX:" + rTargetName,
						    pTarget->getPos().x - pDroppedActor->getPos().x);
						f32 targetDeltaY = pDroppedActor->props.getFloat("revealTargetDeltaY:" + rTargetName,
						    pTarget->getPos().y - pDroppedActor->getPos().y);
						f32Point revealOffset(targetDeltaX, targetDeltaY);
						pTarget->props.setFloat("parentRevealDeltaX", revealOffset.x);
						pTarget->props.setFloat("parentRevealDeltaY", revealOffset.y);
						pTarget->setPos(parentPos);
						pTarget->setHidden(true);
						pTarget->props.set("container", pDroppedActor->getName());
						pTarget->props.set("location", pLocation->getName());
					}
				}
				onPlace();
			}
			else
			{
				pDroppedActor->setHidden(true);
				pDroppedActor->props.set("container", "consumed");
				pDroppedActor->props.set("location", "");
				if (pDroppedActor->getLocation())
					pDroppedActor->getLocation()->removeActor(pDroppedActor);
				pDroppedActor->setLocation(nullptr);
			}
			if (!keepDroppedActor)
				onTap(1);
			retVal = true;
		}

		if (!retVal)
		{ // Toggle trigger check
			std::vector<std::string> toggleTriggers = props.getList("toggleTrigger");
			for (uindex i = 0; i < toggleTriggers.size(); ++i)
			{
				const auto& trig = toggleTriggers[i];
				if (pDroppedActor->getName() == trig)
				{
					props.setBool("toggleTriggered", true);
					bool keepDroppedActor = props.getBool("toggleTriggerKeep", false);
					if (keepDroppedActor)
					{
						observer_ptr<Location> pOldLocation = pDroppedActor->getLocation();
						pLocation->takeActor(pDroppedActor);
						pDroppedActor->setPos(getPos());
						pDroppedActor->setHidden(true);
						pDroppedActor->props.set("container", getName());
						pDroppedActor->props.set("location", pLocation->getName());
						props.setBool(pDroppedActor->getName() + "Revealed", false);
						props.setBool("toggled", true);
						for (const std::string& rTargetName : pDroppedActor->getAllRevealTargets())
						{
							observer_ptr<Actor> pTarget = pOldLocation ? pOldLocation->findActor(rTargetName) : nullptr;
							if (pTarget)
							{
								pLocation->takeActor(pTarget);
								f32Point parentPos = pDroppedActor->getPos();
								f32 targetDeltaX = pDroppedActor->props.getFloat("revealTargetDeltaX:" + rTargetName,
								    pTarget->getPos().x - pDroppedActor->getPos().x);
								f32 targetDeltaY = pDroppedActor->props.getFloat("revealTargetDeltaY:" + rTargetName,
								    pTarget->getPos().y - pDroppedActor->getPos().y);
								pTarget->props.setFloat("parentRevealDeltaX", targetDeltaX);
								pTarget->props.setFloat("parentRevealDeltaY", targetDeltaY);
								pTarget->setPos(parentPos);
								pTarget->setHidden(true);
								pTarget->props.set("container", pDroppedActor->getName());
								pTarget->props.set("location", pLocation->getName());
							}
						}
						onPlace();
					}
					else
					{
						pDroppedActor->setHidden(true);
						pDroppedActor->props.set("container", "consumed");
						pDroppedActor->props.set("location", "");
						if (pDroppedActor->getLocation())
							pDroppedActor->getLocation()->removeActor(pDroppedActor);
						pDroppedActor->setLocation(nullptr);
					}
					if (!keepDroppedActor)
						onTap(1);
					retVal = true;
				}
			}
		}
	}
	return retVal;
}

void Actor::render(SDL_Renderer* pRenderer, f32 alpha)
{
	if (!isHidden())
	{
		Rectangle bounds = getBounds();
		if (isDrawBackground())
			GlyphCache::instance().renderBlankBackground(bounds, alpha);
		GlyphCache::instance().renderGlyph(getActiveGlyph(), bounds, getRotation(), isFlipHoriz(), isFlipVert(), alpha);
	}
}
