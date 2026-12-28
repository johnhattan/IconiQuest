#include "iqh.hpp"
#include "pch.hpp"

Pod::~Pod() = default;

void World::executeLocationHandler(Location& rLocation, const std::string& rPropName)
{
	std::string handler = rLocation.props.get(rPropName);
	if (!handler.empty())
	{
		Glyph locationContext("__location__", &rLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f));
		CommandRegistry::instance().execute(handler, *this, locationContext, 1);
	}
}

bool World::executeGlyphHandler(Glyph& rGlyph, const std::string& rPropName)
{
	bool retVal = false;
	if (rGlyph.props.has(rPropName))
		retVal = CommandRegistry::instance().execute(rGlyph.props.get(rPropName), *this, rGlyph, 1);
	return retVal;
}

World::World() : camera(800.0f, 600.0f)
{
}

World::~World() = default;

bool World::load(const std::string& rWorldPath, const std::string& rAssetsDir)
{
	this->worldPath = rWorldPath;
	this->assetsDir = rAssetsDir;

	locations.clear();
	pods.clear();
	podItems.clear();
	currentLocation = nullptr;
	startLocation = nullptr;
	glyphBeingDragged = nullptr;
	noteAnchorGlyph = nullptr;
	podPointerCaptured = false;

	// Set audio path only (glyph cache is managed by Glyph::setCurrentGame())
	AudioEngine::instance().setSoundsDir(assetsDir + "/_default/sounds");

	bool retVal = true;
	if (!IqXmlLoader::loadWorld(*this, rWorldPath))
	{
		std::cerr << "[World] Failed to load " << rWorldPath << std::endl;
		retVal = false;
	}

	if (retVal)
	{
		// Determine start location from World's currentLocation property, defaulting to first loaded location
		std::string currentLocId = props.get("currentLocation");
		if (!currentLocId.empty())
			startLocation = findLocation(currentLocId);

		if (!startLocation && !locations.empty())
			startLocation = locations.front().get();

		currentLocation = startLocation;
		if (currentLocation)
		{
			props.set("currentLocation", currentLocation->getId());
			camera.instantFrame(currentLocation->getBounds());

			// Play initial sounds
			std::string theme = currentLocation->props.get("soundThemeEnter");
			if (theme.empty())
				theme = currentLocation->props.get("sndThemeEnter");
			if (!theme.empty())
				AudioEngine::instance().playTheme(theme);

			std::string enterSnd = currentLocation->props.get("soundEnter");
			if (!enterSnd.empty())
				AudioEngine::instance().playSfx(enterSnd);

			executeLocationHandler(*currentLocation, "onEnter");
		}

		// Trigger onPlace on all glyphs to set initial states
		for (const auto& loc : locations)
		{
			for (observer_ptr<Glyph> a : loc->getAllGlyphs())
				if (a)
					a->onPlace();
		}
	}

	return retVal;
}

bool World::save()
{
	bool retVal = false;
	if (!worldPath.empty())
		retVal = IqXmlLoader::saveWorld(*this, worldPath);
	return retVal;
}

void World::clearEditFocus()
{
	editFocus = EditFocus::None;
	editFocusLocked = false;
	editFocusedPodName.clear();
}

void World::lockEditFocusToWorld()
{
	editFocus = EditFocus::World;
	editFocusLocked = true;
	editFocusedPodName.clear();
}

void World::lockEditFocusToPod(const std::string& rPodName)
{
	editFocus = EditFocus::Pod;
	editFocusLocked = true;
	editFocusedPodName = rPodName;
}

bool World::canEditWorld() const
{
	bool retVal = true;
	if (editFocusLocked)
		retVal = editFocus != EditFocus::Pod;
	return retVal;
}

bool World::canEditPod(const std::string& rPodName) const
{
	bool retVal = true;
	if (editFocusLocked)
	{
		retVal = editFocus == EditFocus::Pod;
		if (retVal && !editFocusedPodName.empty())
		{
			std::string wanted = editFocusedPodName;
			std::string have = rPodName;
			for (char& rChar : wanted)
				rChar = (char)std::tolower((unsigned char)rChar);
			for (char& rChar : have)
				rChar = (char)std::tolower((unsigned char)rChar);
			retVal = wanted == have;
		}
	}
	return retVal;
}

void World::addLocation(std::unique_ptr<Location> pLoc)
{
	if (pLoc)
	{
		locations.push_back(std::move(pLoc));
	}
}

observer_ptr<Location> World::findLocation(const std::string& rName) const
{
	observer_ptr<Location> retVal = nullptr;
	for (uindex i = 0; (i < locations.size()) && !retVal; ++i)
	{
		const auto& l = locations[i];
		if (l && (l->getId() == rName || l->getName() == rName))
			retVal = l.get();
	}
	return retVal;
}

void World::changeLocation(const std::string& rName, f32 transitionTime, const std::string& rEasing)
{
	observer_ptr<Location> loc = findLocation(rName);
	if (loc && loc != currentLocation)
	{
		currentLocation = loc;
		props.set("currentLocation", loc->getId());
		camera.frameRect(loc->getBounds(), transitionTime, rEasing);
		hideNoteBubble();

		// Clear any active drag/click state when changing locations
		glyphBeingDragged = nullptr;
		clickedGlyph = nullptr;
		podPointerCaptured = false;

		// Play room sound and theme
		std::string theme = loc->props.get("soundThemeEnter");
		if (theme.empty())
			theme = loc->props.get("sndThemeEnter");
		if (!theme.empty())
			AudioEngine::instance().playTheme(theme);

		std::string enterSnd = loc->props.get("soundEnter");
		if (!enterSnd.empty())
			AudioEngine::instance().playSfx(enterSnd);

		executeLocationHandler(*loc, "onEnter");

		for (observer_ptr<Glyph> a : loc->getAllGlyphs())
			if (a)
				a->onPlace();
	}
}

void World::switchGame(const std::string& rGameName, f32 transitionTime, const std::string& rEasing)
{ // Resolve the map path for the new game
	std::string mapFileName = "_map.xml";
	std::filesystem::path newMapPath;

	if (rGameName.empty() || rGameName == "_default")
		newMapPath = std::filesystem::path(gameAssetsRoot) / "_default" / mapFileName;
	else
		newMapPath = std::filesystem::path(gameAssetsRoot) / rGameName / mapFileName;

	// Clear current game state
	locations.clear();
	currentLocation = nullptr;
	startLocation = nullptr;
	glyphBeingDragged = nullptr;
	hideNoteBubble();

	// Update current game and notify subsystems
	currentGame = rGameName;
	Glyph::setCacheCurrentGame(rGameName);
	AudioEngine::instance().setCurrentGame(rGameName);

	// Load the new map
	bool loadSuccess = load(newMapPath.string(), gameAssetsRoot);
	if (!loadSuccess)
		std::cerr << "[World] Failed to load game '" << rGameName << "' from " << newMapPath.string() << std::endl;

	if (loadSuccess)
	{ // Frame the first location with transition
		if (currentLocation)
			camera.frameRect(currentLocation->getBounds(), transitionTime, rEasing);
	}
}

void World::revertWorld()
{
	for (auto& loc : locations)
		if (loc)
			loc->revert();

	glyphBeingDragged = nullptr;
	clickedGlyph = nullptr;
	podPointerCaptured = false;
	hideNoteBubble();

	if (startLocation)
		changeLocation(startLocation->getName(), 0.0f);
}

void World::revertCurrentLocation()
{
	if (currentLocation)
		currentLocation->revert();

	hideNoteBubble();
}

void World::showNoteBubble(observer_ptr<Glyph> pAnchor, const std::vector<std::string>& rNotes, f32 duration)
{
	noteAnchorGlyph = pAnchor;
	activeNotes = rNotes;
	noteTimer = duration;
}

void World::hideNoteBubble()
{
	noteAnchorGlyph = nullptr;
	activeNotes.clear();
	noteTimer = 0.0f;
}

observer_ptr<Pod> World::findPod(const std::string& rName)
{
	observer_ptr<Pod> retVal = nullptr;
	std::string nameLower = rName;
	for (char& rChar : nameLower)
		rChar = (char)std::tolower((unsigned char)rChar);
	for (uindex i = 0; (i < pods.size()) && !retVal; ++i)
	{
		std::string podName = pods[i]->name;
		for (char& rChar : podName)
			rChar = (char)std::tolower((unsigned char)rChar);
		if (podName == nameLower)
			retVal = pods[i].get();
	}
	return retVal;
}

observer_ptr<const Pod> World::findPod(const std::string& rName) const
{
	observer_ptr<const Pod> retVal = nullptr;
	std::string nameLower = rName;
	for (char& rChar : nameLower)
		rChar = (char)std::tolower((unsigned char)rChar);
	for (uindex i = 0; (i < pods.size()) && !retVal; ++i)
	{
		std::string podName = pods[i]->name;
		for (char& rChar : podName)
			rChar = (char)std::tolower((unsigned char)rChar);
		if (podName == nameLower)
			retVal = pods[i].get();
	}
	return retVal;
}

void World::executePodHandler(Pod& rPod, const std::string& rPropName)
{
	std::string handler = rPod.props.get(rPropName);
	if (!handler.empty())
	{
		observer_ptr<Location> pCmdLocation = currentLocation;
		if (!pCmdLocation && !locations.empty())
			pCmdLocation = locations.front().get();

		Glyph podContext("__pod__", pCmdLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f));
		CommandRegistry::instance().execute(handler, *this, podContext, 1);
	}
}

observer_ptr<Glyph> World::pickGlyphAtPoint(const f32Point& rScreenPt) const
{
	return findGlyphAtPoint(rScreenPt);
}

observer_ptr<Glyph> World::pickPodGlyphAtPoint(const f32Point& rScreenPt) const
{
	observer_ptr<Glyph> retVal = nullptr;
	for (usize podIdx = pods.size(); podIdx > 0 && !retVal; --podIdx)
	{
		if (!pods[podIdx - 1] || !pods[podIdx - 1]->isExpanded)
			continue;

		const Pod& rPod = *pods[podIdx - 1];
		f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		if (!podRect.contains(rScreenPt))
			continue;

		f32Point localPt(rScreenPt.x - podRect.x, rScreenPt.y - podRect.y);
		for (usize slotIdx = rPod.glyphs.size(); slotIdx > 0 && !retVal; --slotIdx)
		{
			const auto& pSlot = rPod.glyphs[slotIdx - 1];
			if (!pSlot || pSlot->isHidden())
				continue;

			const auto& rChildren = pSlot->getChildren();
			for (usize childIdx = rChildren.size(); childIdx > 0 && !retVal; --childIdx)
			{
				const auto& pChild = rChildren[childIdx - 1];
				if (pChild && !pChild->isHidden() && pChild->getBounds().contains(localPt))
					retVal = pChild.get();
			}

			if (!retVal && pSlot->getBounds().contains(localPt))
				retVal = pSlot.get();
		}
	}
	return retVal;
}

bool World::detachGlyphFromPod(const observer_ptr<Glyph> pGlyph, bool restoreSize)
{
	bool retVal = false;
	if (pGlyph && pGlyph->getLocation())
	{
		pGlyph->props.set("container", pGlyph->getLocation()->getName());
		retVal = true;
	}
	return retVal;
}

void World::renderEditFocusMask(SDL_Renderer* pRenderer, bool editMode)
{
	if (editMode)
	{
		f32 dpiScale = camera.getDpiScale();
		if (!editFocusLocked || editFocus == EditFocus::World)
		{
			SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_BLEND);
			SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 110);
			for (uindex i = 0; i < pods.size(); ++i)
			{
				if (pods[i]->definedInMap)
				{
					f32Rectangle podRect = pods[i]->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
					SDL_FRect r{ podRect.x * dpiScale, podRect.y * dpiScale, podRect.w * dpiScale, podRect.h * dpiScale };
					SDL_RenderFillRect(pRenderer, &r);
				}
			}
		}
		else if (editFocus == EditFocus::Pod)
		{
			SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_BLEND);
			SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 120);
			SDL_FRect full{ 0.0f, 0.0f, camera.getViewportWidth() * dpiScale, camera.getViewportHeight() * dpiScale };
			SDL_RenderFillRect(pRenderer, &full);
			observer_ptr<Pod> pFocused = findPod(editFocusedPodName);
			if (pFocused && pFocused->definedInMap)
				pFocused->render(pRenderer, camera.getViewportWidth(), camera.getViewportHeight(), dpiScale);
		}
	}
}

observer_ptr<Glyph> World::findGlyphAtPoint(const f32Point& rScreenPt) const
{
	observer_ptr<Glyph> retVal = nullptr;
	f32 minDist = 99999.0f;
	bool found = false;

	if (currentLocation)
	{
		std::vector<observer_ptr<Glyph>> allGlyphs = currentLocation->getAllGlyphs();
		for (usize i = allGlyphs.size(); i > 0; --i)
		{
			observer_ptr<Glyph> a = allGlyphs[i - 1];
			if (!found && a && !a->isHidden())
			{
				f32Rectangle screenBounds = camera.worldToScreenRect(a->getBounds());
				const f32 touchPadding = 12.0f;
				screenBounds.x -= touchPadding;
				screenBounds.y -= touchPadding;
				screenBounds.w += touchPadding * 2.0f;
				screenBounds.h += touchPadding * 2.0f;
				if (screenBounds.contains(rScreenPt))
				{
					f32Point screenCenter = screenBounds.center();
					f32 dist = screenCenter.distance(rScreenPt);
					if (!retVal || dist < minDist)
					{
						minDist = dist;
						retVal = a;
						found = true;
					}
				}
			}
		}
	}

	return retVal;
}

bool World::handleMouseDown(const f32Point& rScreenPt)
{
	bool retVal = false;
	if (mousePressed)
	{
	}
	else
	{
		mousePressed = true;
		mouseScreenPos = rScreenPt;
		podPointerCaptured = false;
		for (uindex podIndex = 0; podIndex < pods.size(); ++podIndex)
		{
			const Pod& rPod = *pods[podIndex];
			if (rPod.definedInMap && rPod.isExpanded)
			{
				f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
				if (podRect.contains(rScreenPt))
				{
					podPointerCaptured = true;
				}
			}
		}

		observer_ptr<Glyph> potentialGlyph =
		    !camera.isTransitioning() ? findGlyphAtPoint(rScreenPt) : nullptr;

		for (uindex i = 0; i < pods.size(); ++i)
		{
			Pod& rPod = *pods[i];
			if (rPod.definedInMap)
			{
				bool wasExpanded = rPod.isExpanded;
				bool preserveExpandedDragTarget = rPod.isExpanded && rPod.isDragTarget() &&
				                                  potentialGlyph && potentialGlyph->isDraggable() &&
				                                  !rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight()).contains(rScreenPt);
				bool handled = preserveExpandedDragTarget ? false :
				                                            rPod.onClick(rScreenPt, camera.getViewportWidth(), camera.getViewportHeight());
				if (rPod.isExpanded != wasExpanded)
				{
					executePodHandler(rPod, rPod.isExpanded ? "onPodOpen" : "onPodClose");
				}
				if (handled)
				{
					retVal = true;
					podPointerCaptured = true;
				}
			}
		}

		if (potentialGlyph)
		{
			clickedGlyph = potentialGlyph;
			clickStartPos = rScreenPt;
			retVal = true;
		}
	}

	return retVal;
}

void World::handleMouseMove(const f32Point& rScreenPt)
{
	mouseScreenPos = rScreenPt;

	// If we have a clicked glyph and haven't started dragging yet
	if (clickedGlyph && !glyphBeingDragged)
	{
		f32 distMoved = clickStartPos.distance(rScreenPt);
		if (distMoved > dragThreshold && clickedGlyph->isDraggable())
		{ // Threshold exceeded, start dragging
			glyphBeingDragged = clickedGlyph;
			draggedFromPod = false; // Glyph is from room
			f32Point worldPt = camera.screenToWorld(clickStartPos);
			if (glyphBeingDragged->getLocation() != currentLocation)
				dragOffset = f32Point(-glyphBeingDragged->getWidth() * 0.5f, -glyphBeingDragged->getHeight() * 0.5f);
			else
				dragOffset = glyphBeingDragged->getWorldPos() - worldPt;
			executeGlyphHandler(*glyphBeingDragged, "onDrag");
		}
	}
}

bool World::handleMouseUp(const f32Point& rScreenPt, i32 numTaps)
{
	bool retVal = false;
	if (!mousePressed)
	{
	}
	else
	{
		mousePressed = false;

		mouseScreenPos = rScreenPt;
		bool podCapturedOnDown = podPointerCaptured;
		bool podCapturedOnUp = false;
		for (uindex podIndex = 0; podIndex < pods.size(); ++podIndex)
		{
			const Pod& rPod = *pods[podIndex];
			if (rPod.definedInMap && rPod.isExpanded)
			{
				f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
				if (podRect.contains(rScreenPt))
					podCapturedOnUp = true;
			}
		}

		if (true && !glyphBeingDragged)
		{
			bool insideAnyPod = false;
			bool anyExpanded = false;
			for (uindex i = 0; i < pods.size(); ++i)
			{
				if (pods[i]->definedInMap)
				{
					f32Rectangle podRect = pods[i]->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
					if (podRect.contains(rScreenPt))
						insideAnyPod = true;
					if (pods[i]->isExpanded)
						anyExpanded = true;
				}
			}
			if (!insideAnyPod && anyExpanded)
			{
				for (uindex i = 0; i < pods.size(); ++i)
				{
					if (pods[i]->definedInMap && pods[i]->isExpanded)
					{
						pods[i]->isExpanded = false;
						executePodHandler(*pods[i], "onPodClose");
					}
				}
				clickedGlyph = nullptr;
				glyphBeingDragged = nullptr;
				retVal = true;
			}
		}

		// If we clicked an glyph but didn't drag (threshold not exceeded), treat it as a tap
		if (clickedGlyph && !glyphBeingDragged && !podCapturedOnDown && !podCapturedOnUp)
			retVal = clickedGlyph->onTap(numTaps);

		// Always clear clickedGlyph at the end
		clickedGlyph = nullptr;

		if (glyphBeingDragged)
		{ // If dragging an item, handle drop
			observer_ptr<Glyph> dragged = glyphBeingDragged;
			glyphBeingDragged = nullptr;

			bool droppedOnIcon = false;

			if (!retVal && dragged)
			{
				for (uindex podIdx = 0; podIdx < pods.size() && !retVal; ++podIdx)
				{
					const Pod& rPod = *pods[podIdx];
					if (!rPod.onDrop.empty())
					{
						f32Rectangle podBounds = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
						f32Point iconPosInPod(0, 0);
						if (rPod.corner == PodCorner::TopRight)
							iconPosInPod = f32Point(0, podBounds.h - rPod.iconSize);
						else if (rPod.corner == PodCorner::TopLeft)
							iconPosInPod = f32Point(podBounds.w - rPod.iconSize, podBounds.h - rPod.iconSize);
						else if (rPod.corner == PodCorner::BottomLeft)
							iconPosInPod = f32Point(podBounds.w - rPod.iconSize, 0);
						f32Rectangle handleBounds(podBounds.x + iconPosInPod.x, podBounds.y + iconPosInPod.y, rPod.iconSize, rPod.iconSize);
						if (handleBounds.contains(rScreenPt))
							retVal = CommandRegistry::instance().execute(rPod.onDrop, *this, *dragged, 1, dragged);
					}
				}
			}

			if (!retVal && currentLocation)
			{ // Check if dropped onto another glyph in current room
				f32Point worldPt = camera.screenToWorld(rScreenPt);
				std::vector<observer_ptr<Glyph>> allGlyphs = currentLocation->getAllGlyphs();
				for (uindex i = 0; (i < allGlyphs.size()) && !retVal; ++i)
				{
					observer_ptr<Glyph> a = allGlyphs[i];
					if (a && a != dragged && !a->isHidden())
					{
						f32 dist = a->getWorldPos().distance(worldPt);
						f32 touchRadius = std::max(a->getWidth(), a->getHeight()) * 0.75f;
						if (dist < touchRadius)
						{
							if (a->onDrop(dragged))
								retVal = true;
						}
					}
				}
			}

			if (!retVal)
			{ // Was in world, snap back to original position
				dragged->setPos(dragged->getOrgPos());

				for (uindex i = 0; i < pods.size(); ++i)
				{
					if (pods[i]->definedInMap && pods[i]->isExpanded)
					{
						pods[i]->isExpanded = false;
						executePodHandler(*pods[i], "onPodClose");
					}
				}
				retVal = true;
			}

			executeGlyphHandler(*dragged, "onDrop");
		}
		else if (!retVal && !podCapturedOnDown && !podCapturedOnUp && currentLocation && !camera.isTransitioning())
		{ // Standard Tap / Click
			bool noteVisible = noteAnchorGlyph && !activeNotes.empty();
			if (noteVisible)
			{
				hideNoteBubble();
				retVal = true;
			}
			else
			{
				observer_ptr<Glyph> closestGlyph = findGlyphAtPoint(rScreenPt);

				if (closestGlyph)
					retVal = closestGlyph->onTap(numTaps);
				else
					hideNoteBubble();
			}
		}
		podPointerCaptured = false;
	}

	return retVal;
}

void World::update(f32 dt)
{
	camera.update(dt);

	if (noteTimer > 0.0f)
	{
		noteTimer -= dt;
		if (noteTimer <= 0.0f)
			hideNoteBubble();
	}

	for (uindex i = 0; i < pods.size(); ++i)
		if (pods[i]->definedInMap)
			pods[i]->update(dt);
}

f32Rectangle World::computeWorldBounds() const
{
	bool hasAny = false;
	f32Rectangle bounds(0.0f, 0.0f, 800.0f, 600.0f);
	for (const auto& pLoc : locations)
	{
		if (pLoc)
		{
			if (!hasAny)
			{
				bounds = pLoc->getBounds();
				hasAny = true;
			}
			else
			{
				bounds = bounds.Union(pLoc->getBounds());
			}
		}
	}
	if (hasAny)
	{
		const f32 padding = 80.0f;
		bounds.x -= padding;
		bounds.y -= padding;
		bounds.w += padding * 2.0f;
		bounds.h += padding * 2.0f;
	}
	return bounds;
}

void World::render(SDL_Renderer* pRenderer)
{
	f32 dpiScale = camera.getDpiScale();

	if (worldOverview)
	{
		SDL_SetRenderDrawColor(pRenderer, 18, 20, 26, 255);
		SDL_RenderClear(pRenderer);

		for (const auto& pLoc : locations)
		{
			if (pLoc)
			{
				f32Rectangle screenBounds = camera.worldToScreenRect(pLoc->getBounds());
				screenBounds.x *= dpiScale;
				screenBounds.y *= dpiScale;
				screenBounds.w *= dpiScale;
				screenBounds.h *= dpiScale;

				SDL_FRect rect{ screenBounds.x, screenBounds.y, screenBounds.w, screenBounds.h };
				Color bg = pLoc->getBackgroundColor();
				SDL_SetRenderDrawColor(pRenderer, bg.r, bg.g, bg.b, 220);
				SDL_RenderFillRect(pRenderer, &rect);

				if (pLoc.get() == selectedLocation.get())
					SDL_SetRenderDrawColor(pRenderer, 255, 220, 64, 255);
				else if (pLoc.get() == currentLocation.get())
					SDL_SetRenderDrawColor(pRenderer, 96, 196, 255, 255);
				else
					SDL_SetRenderDrawColor(pRenderer, 130, 140, 160, 255);

				SDL_RenderRect(pRenderer, &rect);

				if (pLoc.get() == selectedLocation.get())
				{
					const f32 handleSize = 8.0f * dpiScale;
					const f32 halfHandle = handleSize * 0.5f;
					SDL_FRect handles[4] = {
						{ screenBounds.x - halfHandle, screenBounds.y - halfHandle, handleSize, handleSize },
						{ screenBounds.x + screenBounds.w - halfHandle, screenBounds.y - halfHandle, handleSize, handleSize },
						{ screenBounds.x - halfHandle, screenBounds.y + screenBounds.h - halfHandle, handleSize, handleSize },
						{ screenBounds.x + screenBounds.w - halfHandle, screenBounds.y + screenBounds.h - halfHandle, handleSize, handleSize }
					};
					SDL_RenderFillRects(pRenderer, handles, 4);
				}

				FontEngine::instance().renderText(pRenderer, pLoc->getName(), screenBounds, Color{ 240, 240, 245, 255 }, true, dpiScale);
			}
		}
	}
	else
	{

		// 1. Draw Location Background
		Color bgColor = currentLocation ? currentLocation->getBackgroundColor() : Color{ 15, 15, 20, 255 };
		SDL_SetRenderDrawColor(pRenderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a);
		SDL_RenderClear(pRenderer);

		if (currentLocation)
		{ // 2. Draw Location glyphs (pre-order so parents render before children)
			for (observer_ptr<Glyph> a : currentLocation->getAllGlyphs())
			{
				if (a && !a->isHidden() && a != glyphBeingDragged)
				{
					f32Rectangle screenBounds = camera.worldToScreenRect(a->getBounds());
					// Scale to physical pixels
					screenBounds.x *= dpiScale;
					screenBounds.y *= dpiScale;
					screenBounds.w *= dpiScale;
					screenBounds.h *= dpiScale;

					if (a->isDrawBackground())
						Glyph::renderCachedBlankBackground(screenBounds);
					Glyph::renderCachedGlyph(a->getActiveGlyph(), screenBounds, a->getRotation(), a->isFlipHoriz(), a->isFlipVert(), 1.0f, a->props.get("tint"));

					if (a == selectedGlyph)
					{
						SDL_FRect rect{ screenBounds.x, screenBounds.y, screenBounds.w, screenBounds.h };
						SDL_SetRenderDrawColor(pRenderer, 255, 220, 64, 255);
						SDL_RenderRect(pRenderer, &rect);

						const f32 handleSize = 8.0f * dpiScale;
						const f32 halfHandle = handleSize * 0.5f;
						SDL_FRect handles[4] = {
							{ screenBounds.x - halfHandle, screenBounds.y - halfHandle, handleSize, handleSize },
							{ screenBounds.x + screenBounds.w - halfHandle, screenBounds.y - halfHandle, handleSize, handleSize },
							{ screenBounds.x - halfHandle, screenBounds.y + screenBounds.h - halfHandle, handleSize, handleSize },
							{ screenBounds.x + screenBounds.w - halfHandle, screenBounds.y + screenBounds.h - halfHandle, handleSize, handleSize }
						};
						SDL_RenderFillRects(pRenderer, handles, 4);
					}
				}
			}
		}

		renderNoteBubble(pRenderer); // 3. Draw Note / Speech Bubble if active

		for (uindex i = 0; i < pods.size(); ++i)
			if (pods[i]->definedInMap)
				pods[i]->render(pRenderer, camera.getViewportWidth(), camera.getViewportHeight(), dpiScale);

		if (glyphBeingDragged)
		{ // 5. Draw Glyph Being Dragged (Ceiling layer under mouse)
			f32 w = glyphBeingDragged->getWidth() * camera.getScale();
			f32 h = glyphBeingDragged->getHeight() * camera.getScale();

			f32Point dragPosLogical;
			if (draggedFromPod)
			{
				// For pods, dragOffset is in screen space
				dragPosLogical = mouseScreenPos + dragOffset;
			}
			else
			{
				// For world drags, dragOffset is in world space
				f32Point dragPosWorld = camera.screenToWorld(mouseScreenPos) + dragOffset;
				dragPosLogical = camera.worldToScreen(dragPosWorld);
			}

			// Scale to physical pixels
			f32Point dragPosScreen = dragPosLogical * dpiScale;
			f32Rectangle dragBounds(dragPosScreen.x - w * dpiScale * 0.5f, dragPosScreen.y - h * dpiScale * 0.5f, w * dpiScale, h * dpiScale);
			if (glyphBeingDragged->isDrawBackground())
				Glyph::renderCachedBlankBackground(dragBounds, 0.9f);

			Glyph::renderCachedGlyph(glyphBeingDragged->getActiveGlyph(), dragBounds, glyphBeingDragged->getRotation(), glyphBeingDragged->isFlipHoriz(), glyphBeingDragged->isFlipVert(), 0.9f, glyphBeingDragged->props.get("tint"));
		}
	}
}

void World::renderNoteBubble(SDL_Renderer* pRenderer)
{
	if (noteAnchorGlyph && !activeNotes.empty())
	{
		f32 dpiScale = camera.getDpiScale();
		f32Point anchorScreen = camera.worldToScreen(noteAnchorGlyph->getWorldPos());

		// activeNotes contains entries that could be either:
		// - Text notes: bracketed with # (e.g., "#Copyright (c) 2015#")
		// - Glyph names: not bracketed (e.g., "glyphBottle")

		std::string bubbleText;
		std::vector<std::string> glyphNotes;
		bool hasTextContent = false;

		for (uindex i = 0; i < activeNotes.size(); ++i)
		{
			const std::string& noteEntry = activeNotes[i];

			if (!(noteEntry == "blank" || noteEntry.empty()))
			{ // Check if this is text (bracketed with #)
				if (!noteEntry.empty() && noteEntry.front() == '#' && noteEntry.back() == '#')
				{ // Strip the # brackets and treat as text
					std::string textContent = noteEntry.substr(1, noteEntry.length() - 2);
					if (!textContent.empty())
					{
						if (!bubbleText.empty())
							bubbleText += "\n";
						bubbleText += textContent;
						hasTextContent = true;
					}
				}
				else
				{ // It's a glyph name
					glyphNotes.push_back(noteEntry);
				}
			}
		}

		if (hasTextContent)
		{ // If we have text content, render it
			f32 textPadding = 12.0f;
			f32 maxWidth = 300.0f;
			f32 glyphIconSize = 32.0f;
			f32 glyphGap = 8.0f;
			f32 textGlyphGap = 10.0f;

			i32 textW = FontEngine::instance().getTextWidth(bubbleText);
			i32 textH = FontEngine::instance().getTextHeight(bubbleText);
			f32 glyphRowW = 0.0f;
			f32 glyphRowH = 0.0f;
			if (!glyphNotes.empty())
			{
				glyphRowW = glyphNotes.size() * glyphIconSize + (glyphNotes.size() - 1) * glyphGap;
				glyphRowH = glyphIconSize;
			}

			f32 contentW = std::max((f32)textW, glyphRowW);
			f32 bubbleW = std::min((f32)(contentW + textPadding * 2.0f), maxWidth);
			f32 bubbleH = (f32)(textH + textPadding * 2.0f);
			if (glyphRowH > 0.0f)
				bubbleH += textGlyphGap + glyphRowH;

			f32 bubbleX = anchorScreen.x - bubbleW * 0.5f;
			f32 bubbleY = anchorScreen.y - (noteAnchorGlyph->getHeight() * camera.getScale() * 0.5f) - bubbleH - 12.0f;

			// Scale to physical pixels
			f32 bubbleXPhys = bubbleX * dpiScale;
			f32 bubbleYPhys = bubbleY * dpiScale;
			f32 bubbleWPhys = bubbleW * dpiScale;
			f32 bubbleHPhys = bubbleH * dpiScale;

			// Background bubble rect
			roundedBoxRGBA(pRenderer, (i16)bubbleXPhys, (i16)bubbleYPhys, (i16)(bubbleXPhys + bubbleWPhys), (i16)(bubbleYPhys + bubbleHPhys), (i16)(20 * dpiScale), 240, 240, 245, 230);
			roundedRectangleRGBA(pRenderer, (i16)bubbleXPhys, (i16)bubbleYPhys, (i16)(bubbleXPhys + bubbleWPhys), (i16)(bubbleYPhys + bubbleHPhys), (i16)(20 * dpiScale), 40, 40, 45, 255);

			f32Rectangle textRect(
			    bubbleXPhys + textPadding * dpiScale,
			    bubbleYPhys + textPadding * dpiScale,
			    bubbleWPhys - textPadding * dpiScale * 2.0f,
			    textH * dpiScale);
			Color textColor(40, 40, 45, 255);
			FontEngine::instance().renderText(pRenderer, bubbleText, textRect, textColor, true, dpiScale);

			if (!glyphNotes.empty())
			{
				f32 glyphRowWPhys = glyphRowW * dpiScale;
				f32 glyphIconSizePhys = glyphIconSize * dpiScale;
				f32 glyphGapPhys = glyphGap * dpiScale;
				f32 glyphYPhys = bubbleYPhys + textPadding * dpiScale + textH * dpiScale + textGlyphGap * dpiScale;
				f32 glyphXPhys = bubbleXPhys + (bubbleWPhys - glyphRowWPhys) * 0.5f;
				for (uindex i = 0; i < glyphNotes.size(); ++i)
				{
					f32 ix = glyphXPhys + i * (glyphIconSizePhys + glyphGapPhys);
					f32Rectangle iconBounds(ix, glyphYPhys, glyphIconSizePhys, glyphIconSizePhys);
					Glyph::renderCachedGlyph(glyphNotes[i], iconBounds);
				}
			}
		}
		else if (!glyphNotes.empty())
		{ // Render glyphs with consistent rounded rectangle styling
			f32 iconSize = 40.0f;
			f32 padding = 12.0f;
			f32 gap = 8.0f;
			f32 totalW = glyphNotes.size() * iconSize + (glyphNotes.size() - 1) * gap + padding * 2.0f;
			f32 totalH = iconSize + padding * 2.0f;

			f32 bubbleX = anchorScreen.x - totalW * 0.5f;
			f32 bubbleY = anchorScreen.y - (noteAnchorGlyph->getHeight() * camera.getScale() * 0.5f) - totalH - 12.0f;

			// Scale to physical pixels
			bubbleX *= dpiScale;
			bubbleY *= dpiScale;
			totalW *= dpiScale;
			totalH *= dpiScale;
			iconSize *= dpiScale;
			padding *= dpiScale;
			gap *= dpiScale;

			// Background bubble rect with rounded corners (matching text note style)
			roundedBoxRGBA(pRenderer, (i16)bubbleX, (i16)bubbleY, (i16)(bubbleX + totalW), (i16)(bubbleY + totalH), (i16)(20 * dpiScale), 240, 240, 245, 230);
			roundedRectangleRGBA(pRenderer, (i16)bubbleX, (i16)bubbleY, (i16)(bubbleX + totalW), (i16)(bubbleY + totalH), (i16)(20 * dpiScale), 40, 40, 45, 255);

			for (uindex i = 0; i < glyphNotes.size(); ++i)
			{ // Render sequence of note icons
				f32 ix = bubbleX + padding + i * (iconSize + gap);
				f32 iy = bubbleY + padding;
				f32Rectangle iconBounds(ix, iy, iconSize, iconSize);
				Glyph::renderCachedGlyph(glyphNotes[i], iconBounds);
			}
		}
	}
}
