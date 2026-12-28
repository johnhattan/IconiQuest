#include "World.hpp"
#include "AudioEngine.hpp"
#include "Commands.hpp"
#include "FontEngine.hpp"
#include "Glyph.hpp"
#include "IqXmlLoader.hpp"
#include "pch.hpp"

namespace
{
	struct PodAcceptConfig
	{
		bool matches = false;
		bool resize = false;
	};

	PodAcceptConfig parsePodAccept(const std::string& rOnDrop, const std::string& rDroppedName)
	{
		PodAcceptConfig retVal;
		std::stringstream ss(rOnDrop);
		std::string segment;
		while (std::getline(ss, segment, ';'))
		{
			std::stringstream segStream(segment);
			std::string cmdName;
			segStream >> cmdName;
			if (cmdName == "accept")
			{
				std::string targetName;
				segStream >> targetName;
				bool targetMatch = targetName.empty() || targetName == "dropped" || targetName == rDroppedName;
				bool resize = false;
				std::string token;
				while (segStream >> token)
				{
					usize eqPos = token.find('=');
					if (eqPos != std::string::npos && token.substr(0, eqPos) == "resize")
						resize = token.substr(eqPos + 1) == "true";
				}
				if (targetMatch)
				{
					retVal.matches = true;
					retVal.resize = resize;
				}
			}
		}
		return retVal;
	}

	std::string getPodSlotDropHandler(const Pod::Slot& rSlot)
	{
		std::string retVal = rSlot.props.get("onDropped");
		if (retVal.empty())
			retVal = rSlot.props.get("onDrop");
		return retVal;
	}

	void executeLocationHandler(World& rWorld, Location& rLocation, const std::string& rPropName)
	{
		std::string handler = rLocation.props.get(rPropName);
		if (!handler.empty())
		{
			Glyph locationContext("__location__", &rLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f));
			CommandRegistry::instance().execute(handler, rWorld, locationContext, 1);
		}
	}

	bool executeGlyphHandler(World& rWorld, Glyph& rGlyph, const std::string& rPropName)
	{
		bool retVal = false;
		if (rGlyph.props.has(rPropName))
			retVal = CommandRegistry::instance().execute(rGlyph.props.get(rPropName), rWorld, rGlyph, 1);
		return retVal;
	}
} // namespace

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
	inventoryItems.clear();
	inventoryOriginalSizes.clear();
	inventoryOpen = false;
	currentLocation = nullptr;
	startLocation = nullptr;
	actorBeingDragged = nullptr;
	noteAnchorActor = nullptr;
	clickedPodSlot = -1;
	clickedPodName.clear();
	draggedFromPodSlot = -1;
	draggedFromPodName.clear();
	podSlotDragInProgress = false;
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

			executeLocationHandler(*this, *currentLocation, "onEnter");
		}

		// Trigger onPlace on all actors to set initial states
		for (const auto& loc : locations)
		{
			for (observer_ptr<Glyph> a : loc->getAllActors())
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
		actorBeingDragged = nullptr;
		clickedActor = nullptr;
		clickedInventorySlot = -1;
		inventoryDragInProgress = false;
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

		executeLocationHandler(*this, *loc, "onEnter");

		for (observer_ptr<Glyph> a : loc->getAllActors())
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
	inventoryItems.clear();
	actorBeingDragged = nullptr;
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

	inventoryItems.clear();
	actorBeingDragged = nullptr;
	clickedActor = nullptr;
	clickedInventorySlot = -1;
	inventoryDragInProgress = false;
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
	noteAnchorActor = pAnchor;
	activeNotes = rNotes;
	noteTimer = duration;
}

void World::hideNoteBubble()
{
	noteAnchorActor = nullptr;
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
		std::string podName = pods[i].name;
		for (char& rChar : podName)
			rChar = (char)std::tolower((unsigned char)rChar);
		if (podName == nameLower)
			retVal = &pods[i];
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
		std::string podName = pods[i].name;
		for (char& rChar : podName)
			rChar = (char)std::tolower((unsigned char)rChar);
		if (podName == nameLower)
			retVal = &pods[i];
	}
	return retVal;
}

observer_ptr<Pod> World::findFirstSlotPod()
{
	observer_ptr<Pod> retVal = nullptr;
	for (uindex i = 0; (i < pods.size()) && !retVal; ++i)
	{
		bool hasSlots = !pods[i].slots.empty();
		bool hasGrid = pods[i].inventoryCols > 0 && pods[i].inventoryRows > 0;
		if (pods[i].definedInMap && (hasSlots || hasGrid))
			retVal = &pods[i];
	}
	return retVal;
}

observer_ptr<const Pod> World::findFirstSlotPod() const
{
	observer_ptr<const Pod> retVal = nullptr;
	for (uindex i = 0; (i < pods.size()) && !retVal; ++i)
	{
		bool hasSlots = !pods[i].slots.empty();
		bool hasGrid = pods[i].inventoryCols > 0 && pods[i].inventoryRows > 0;
		if (pods[i].definedInMap && (hasSlots || hasGrid))
			retVal = &pods[i];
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

bool World::isItemInInventory(const observer_ptr<Glyph> pActor) const
{
	bool retVal = false;
	if (pActor)
	{
		for (uindex i = 0; (i < inventoryItems.size()) && !retVal; ++i)
			if (inventoryItems[i] && inventoryItems[i] == pActor)
				retVal = true;
	}
	return retVal;
}

observer_ptr<Glyph> World::pickActorAtPoint(const f32Point& rScreenPt) const
{
	return findActorAtPoint(rScreenPt);
}

observer_ptr<Glyph> World::pickInventoryActorAtPoint(const f32Point& rScreenPt) const
{
	observer_ptr<Glyph> retVal = nullptr;
	i32 slotIndex = findInventorySlotAtPoint(rScreenPt);
	if (slotIndex >= 0 && slotIndex < (i32)inventoryItems.size())
		retVal = inventoryItems[slotIndex];
	return retVal;
}

bool World::pickPodSlotAtPoint(const f32Point& rScreenPt, std::string& rOutPodName, i32& rOutSlotIndex) const
{
	bool retVal = false;
	rOutPodName.clear();
	rOutSlotIndex = -1;
	for (uindex podIndex = 0; (podIndex < pods.size()) && !retVal; ++podIndex)
	{
		const Pod& rPod = pods[podIndex];
		if (rPod.definedInMap && canEditPod(rPod.name))
		{
			f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
			if (podRect.contains(rScreenPt))
			{
				for (uindex slotIndex = 0; (slotIndex < rPod.slots.size()) && !retVal; ++slotIndex)
				{
					const Pod::Slot& rSlot = rPod.slots[slotIndex];
					f32Rectangle slotRect(podRect.x + rSlot.bounds.x, podRect.y + rSlot.bounds.y, rSlot.bounds.w, rSlot.bounds.h);
					if (slotRect.contains(rScreenPt))
					{
						rOutPodName = rPod.name;
						rOutSlotIndex = (i32)slotIndex;
						retVal = true;
					}
				}
			}
		}
	}
	return retVal;
}

i32 World::findInventorySlotForActor(const observer_ptr<Glyph> pActor) const
{
	i32 retVal = -1;
	if (pActor)
	{
		for (uindex i = 0; (i < inventoryItems.size()) && retVal < 0; ++i)
			if (inventoryItems[i] && inventoryItems[i] == pActor)
				retVal = (i32)i;
	}
	return retVal;
}

bool World::getInventoryActorScreenBounds(const observer_ptr<Glyph> pActor, f32Rectangle& rOutBounds) const
{
	bool retVal = false;
	observer_ptr<const Pod> pInventoryPod = findFirstSlotPod();
	i32 slotIndex = findInventorySlotForActor(pActor);
	if (pInventoryPod && pInventoryPod->isExpanded && slotIndex >= 0)
	{
		f32Rectangle podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		if (!pInventoryPod->slots.empty() && slotIndex < (i32)pInventoryPod->slots.size())
		{
			const Pod::Slot& rSlot = pInventoryPod->slots[slotIndex];
			rOutBounds = f32Rectangle(podRect.x + rSlot.bounds.x, podRect.y + rSlot.bounds.y, rSlot.bounds.w, rSlot.bounds.h);
			retVal = true;
		}
	}
	return retVal;
}

bool World::moveInventoryActorByScreenDelta(const observer_ptr<Glyph> pActor, const f32Point& rDeltaScreen)
{
	bool retVal = false;
	observer_ptr<Pod> pInventoryPod = findFirstSlotPod();
	i32 slotIndex = findInventorySlotForActor(pActor);
	if (pInventoryPod && pInventoryPod->isExpanded && slotIndex >= 0 && !pInventoryPod->slots.empty() && slotIndex < (i32)pInventoryPod->slots.size())
	{
		Pod::Slot& rSlot = pInventoryPod->slots[slotIndex];
		rSlot.bounds.x += rDeltaScreen.x;
		rSlot.bounds.y += rDeltaScreen.y;
		rSlot.props.setFloat("x", rSlot.bounds.x);
		rSlot.props.setFloat("y", rSlot.bounds.y);
		retVal = true;
	}
	return retVal;
}

bool World::resizeInventoryActorFromScreenRect(const observer_ptr<Glyph> pActor, const f32Rectangle& rScreenRect)
{
	bool retVal = false;
	observer_ptr<Pod> pInventoryPod = findFirstSlotPod();
	i32 slotIndex = findInventorySlotForActor(pActor);
	if (pInventoryPod && pInventoryPod->isExpanded && slotIndex >= 0 && !pInventoryPod->slots.empty() && slotIndex < (i32)pInventoryPod->slots.size())
	{
		f32Rectangle podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		Pod::Slot& rSlot = pInventoryPod->slots[slotIndex];
		rSlot.bounds.x = rScreenRect.x - podRect.x;
		rSlot.bounds.y = rScreenRect.y - podRect.y;
		rSlot.bounds.w = std::max(8.0f, rScreenRect.w);
		rSlot.bounds.h = std::max(8.0f, rScreenRect.h);
		rSlot.props.setFloat("x", rSlot.bounds.x);
		rSlot.props.setFloat("y", rSlot.bounds.y);
		rSlot.props.setFloat("w", rSlot.bounds.w);
		rSlot.props.setFloat("h", rSlot.bounds.h);
		retVal = true;
	}
	return retVal;
}

bool World::getPodSlotScreenBounds(const std::string& rPodName, i32 slotIndex, f32Rectangle& rOutBounds) const
{
	bool retVal = false;
	observer_ptr<const Pod> pPod = findPod(rPodName);
	if (pPod && pPod->isExpanded && slotIndex >= 0 && slotIndex < (i32)pPod->slots.size())
	{
		f32Rectangle podRect = pPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		const Pod::Slot& rSlot = pPod->slots[(uindex)slotIndex];
		rOutBounds = f32Rectangle(podRect.x + rSlot.bounds.x, podRect.y + rSlot.bounds.y, rSlot.bounds.w, rSlot.bounds.h);
		retVal = true;
	}
	return retVal;
}

bool World::movePodSlotByScreenDelta(const std::string& rPodName, i32 slotIndex, const f32Point& rDeltaScreen)
{
	bool retVal = false;
	observer_ptr<Pod> pPod = findPod(rPodName);
	if (pPod && pPod->isExpanded && slotIndex >= 0 && slotIndex < (i32)pPod->slots.size())
	{
		Pod::Slot& rSlot = pPod->slots[(uindex)slotIndex];
		rSlot.bounds.x += rDeltaScreen.x;
		rSlot.bounds.y += rDeltaScreen.y;
		rSlot.props.setFloat("x", rSlot.bounds.x);
		rSlot.props.setFloat("y", rSlot.bounds.y);
		retVal = true;
	}
	return retVal;
}

bool World::resizePodSlotFromScreenRect(const std::string& rPodName, i32 slotIndex, const f32Rectangle& rScreenRect)
{
	bool retVal = false;
	observer_ptr<Pod> pPod = findPod(rPodName);
	if (pPod && pPod->isExpanded && slotIndex >= 0 && slotIndex < (i32)pPod->slots.size())
	{
		f32Rectangle podRect = pPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		Pod::Slot& rSlot = pPod->slots[(uindex)slotIndex];
		rSlot.bounds.x = rScreenRect.x - podRect.x;
		rSlot.bounds.y = rScreenRect.y - podRect.y;
		rSlot.bounds.w = std::max(8.0f, rScreenRect.w);
		rSlot.bounds.h = std::max(8.0f, rScreenRect.h);
		rSlot.props.setFloat("x", rSlot.bounds.x);
		rSlot.props.setFloat("y", rSlot.bounds.y);
		rSlot.props.setFloat("w", rSlot.bounds.w);
		rSlot.props.setFloat("h", rSlot.bounds.h);
		retVal = true;
	}
	return retVal;
}

bool World::assignActorToPodSlot(const observer_ptr<Glyph> pActor, const std::string& rPodName, i32 slotIndex)
{
	bool retVal = false;
	observer_ptr<Pod> pPod = findPod(rPodName);
	if (pActor && pPod && pPod->definedInMap && slotIndex >= 0 && slotIndex < (i32)pPod->slots.size())
	{
		Pod::Slot& rSlot = pPod->slots[(uindex)slotIndex];
		std::string dropHandler = getPodSlotDropHandler(rSlot);
		PodAcceptConfig acceptCfg = parsePodAccept(dropHandler, pActor->getName());
		bool slotAccepts = dropHandler.empty() || acceptCfg.matches;
		if (slotAccepts)
		{
			detachActorFromPod(pActor, true);

			while ((i32)inventoryItems.size() <= slotIndex)
				inventoryItems.push_back(nullptr);
			inventoryItems[slotIndex] = pActor;

			inventoryOriginalSizes[pActor.get()] = f32Size(pActor->getWidth(), pActor->getHeight());
			if (acceptCfg.resize)
				pActor->setSize(rSlot.bounds.w, rSlot.bounds.h);

			std::string slotName = rSlot.name.empty() ? "inventory" : rSlot.name;
			pActor->props.set("container", slotName);
			if (pActor->getLocation())
				pActor->props.set("location", pActor->getLocation()->getName());

			clickedPodName = rPodName;
			clickedPodSlot = slotIndex;
			retVal = true;
		}
	}
	return retVal;
}

bool World::detachActorFromPod(const observer_ptr<Glyph> pActor, bool restoreSize)
{
	bool retVal = false;
	if (pActor)
	{
		for (uindex i = 0; i < inventoryItems.size(); ++i)
		{
			if (inventoryItems[i] && inventoryItems[i] == pActor)
			{
				inventoryItems[i] = nullptr;
				if (restoreSize)
				{
					auto itSize = inventoryOriginalSizes.find(pActor.get());
					if (itSize != inventoryOriginalSizes.end())
						pActor->setSize(itSize->second.width, itSize->second.height);
				}
				if (pActor->getLocation())
					pActor->props.set("container", pActor->getLocation()->getName());
				retVal = true;
			}
		}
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
				if (pods[i].definedInMap)
				{
					f32Rectangle podRect = pods[i].getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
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
			{
				pFocused->render(pRenderer, camera.getViewportWidth(), camera.getViewportHeight(), dpiScale);
			}
		}

		if (selectedActor && isItemInInventory(selectedActor))
		{
			f32Rectangle slotBounds;
			if (getInventoryActorScreenBounds(selectedActor, slotBounds))
			{
				f32Rectangle screenBounds = slotBounds;
				screenBounds.x *= dpiScale;
				screenBounds.y *= dpiScale;
				screenBounds.w *= dpiScale;
				screenBounds.h *= dpiScale;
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
		else if (!clickedPodName.empty() && clickedPodSlot >= 0)
		{
			f32Rectangle slotBounds;
			if (getPodSlotScreenBounds(clickedPodName, clickedPodSlot, slotBounds))
			{
				f32Rectangle screenBounds = slotBounds;
				screenBounds.x *= dpiScale;
				screenBounds.y *= dpiScale;
				screenBounds.w *= dpiScale;
				screenBounds.h *= dpiScale;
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

observer_ptr<Glyph> World::findActorAtPoint(const f32Point& rScreenPt) const
{
	observer_ptr<Glyph> retVal = nullptr;
	f32 minDist = 99999.0f;
	bool found = false;

	if (currentLocation)
	{
		std::vector<observer_ptr<Glyph>> allActors = currentLocation->getAllActors();
		for (usize i = allActors.size(); i > 0; --i)
		{
			observer_ptr<Glyph> a = allActors[i - 1];
			if (!found && a && !a->isHidden() && !isItemInInventory(a))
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
			const Pod& rPod = pods[podIndex];
			if (rPod.definedInMap && rPod.isExpanded)
			{
				f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
				if (podRect.contains(rScreenPt))
				{
					podPointerCaptured = true;
				}
			}
		}

		// First, check if clicking on a draggable actor outside the inventory
		observer_ptr<Glyph> potentialActor =
		    !camera.isTransitioning() ? findActorAtPoint(rScreenPt) : nullptr;

		observer_ptr<Pod> pInventoryPod = findFirstSlotPod();
		bool inventoryPodHandled = false;
		bool inventoryInteriorClicked = false;
		bool inventoryIconClicked = false;
		if (pInventoryPod)
		{
			f32Rectangle inventoryPodRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
			inventoryInteriorClicked = pInventoryPod->isExpanded && inventoryPodRect.contains(rScreenPt);

			f32Point inventoryIconPos(0.0f, 0.0f);
			if (pInventoryPod->corner == PodCorner::TopLeft)
				inventoryIconPos = f32Point(inventoryPodRect.w - pInventoryPod->iconSize, inventoryPodRect.h - pInventoryPod->iconSize);
			else if (pInventoryPod->corner == PodCorner::TopRight)
				inventoryIconPos = f32Point(0.0f, inventoryPodRect.h - pInventoryPod->iconSize);
			else if (pInventoryPod->corner == PodCorner::BottomLeft)
				inventoryIconPos = f32Point(inventoryPodRect.w - pInventoryPod->iconSize, 0.0f);

			f32Rectangle inventoryIconRect(
			    inventoryPodRect.x + inventoryIconPos.x,
			    inventoryPodRect.y + inventoryIconPos.y,
			    pInventoryPod->iconSize,
			    pInventoryPod->iconSize);
			inventoryIconClicked = pInventoryPod->isExpanded && inventoryIconRect.contains(rScreenPt);
		}

		if (pInventoryPod && inventoryIconClicked)
		{
			bool wasExpanded = pInventoryPod->isExpanded;
			inventoryPodHandled = pInventoryPod->onClick(rScreenPt, camera.getViewportWidth(), camera.getViewportHeight());
			if (pInventoryPod->isExpanded != wasExpanded)
				executePodHandler(*pInventoryPod, pInventoryPod->isExpanded ? "onPodOpen" : "onPodClose");
			inventoryOpen = pInventoryPod->isExpanded;
			retVal = inventoryPodHandled;
			podPointerCaptured = inventoryPodHandled;
		}
		else if (pInventoryPod && inventoryInteriorClicked)
		{
			i32 slotIndex = findInventorySlotAtPoint(rScreenPt);
			if (slotIndex >= 0 && slotIndex < (i32)inventoryItems.size() && inventoryItems[slotIndex])
			{
				clickedInventorySlot = slotIndex;
				clickStartPos = rScreenPt;
				retVal = true;
			}
			else
				retVal = true;
			podPointerCaptured = true;
		}

		if (!retVal)
		{
			for (uindex i = 0; i < pods.size(); ++i)
			{
				Pod& rPod = pods[i];
				if (rPod.definedInMap)
				{
					bool wasExpanded = rPod.isExpanded;
					bool preserveExpandedDragTarget = rPod.isExpanded && rPod.isDragTarget() &&
					                                  potentialActor && potentialActor->isDraggable() &&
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
		}

		if (pInventoryPod)
		{
			inventoryOpen = pInventoryPod->isExpanded;
		}
		else
			inventoryOpen = false;

		if (!retVal && pInventoryPod && inventoryOpen)
		{
			f32Rectangle podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
			if (podRect.contains(rScreenPt))
			{
				i32 slotIndex = findInventorySlotAtPoint(rScreenPt);
				if (slotIndex >= 0 && slotIndex < (i32)inventoryItems.size() && inventoryItems[slotIndex])
				{
					clickedInventorySlot = slotIndex;
					clickStartPos = rScreenPt;
					retVal = true;
				}
				else if (!retVal)
					retVal = true;
			}
			else if (potentialActor)
			{
				clickedActor = potentialActor;
				clickStartPos = rScreenPt;
				retVal = true;
			}
		}
		else if (potentialActor)
		{
			clickedActor = potentialActor;
			clickStartPos = rScreenPt;
			retVal = true;
		}
	}

	return retVal;
}

void World::handleMouseMove(const f32Point& rScreenPt)
{
	mouseScreenPos = rScreenPt;

	observer_ptr<Pod> pInventoryPod = findFirstSlotPod();

	// Track hovering over inventory pod icon during drag for auto-expand
	if (actorBeingDragged && pInventoryPod)
	{
		f32Rectangle podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		f32Point iconPosInPod = f32Point(0, 0);

		if (pInventoryPod->corner == PodCorner::TopRight)
			iconPosInPod = f32Point(0, podRect.h - pInventoryPod->iconSize);
		else if (pInventoryPod->corner == PodCorner::TopLeft)
			iconPosInPod = f32Point(podRect.w - pInventoryPod->iconSize, podRect.h - pInventoryPod->iconSize);
		else if (pInventoryPod->corner == PodCorner::BottomLeft)
			iconPosInPod = f32Point(podRect.w - pInventoryPod->iconSize, 0);
		else
			iconPosInPod = f32Point(0, 0);

		f32Rectangle iconRectLogical(podRect.x + iconPosInPod.x, podRect.y + iconPosInPod.y, pInventoryPod->iconSize, pInventoryPod->iconSize);
		if (iconRectLogical.contains(rScreenPt))
		{
			podHoverTimer += 0.016f;
			if (podHoverTimer >= podAutoExpandDelay && !pInventoryPod->isExpanded)
			{
				bool wasExpanded = pInventoryPod->isExpanded;
				pInventoryPod->isExpanded = true;
				inventoryOpen = true;
				if (pInventoryPod->isExpanded != wasExpanded)
					executePodHandler(*pInventoryPod, "onPodOpen");
			}
		}
		else
		{
			podHoverTimer = 0.0f;
		}
	}
	else
	{
		podHoverTimer = 0.0f;
	}

	// If we have a clicked actor and haven't started dragging yet
	if (clickedActor && !actorBeingDragged)
	{
		f32 distMoved = clickStartPos.distance(rScreenPt);
		if (distMoved > dragThreshold && clickedActor->isDraggable())
		{ // Threshold exceeded, start dragging
			actorBeingDragged = clickedActor;
			draggedFromInventory = false; // Glyph is from room, not inventory
			f32Point worldPt = camera.screenToWorld(clickStartPos);
			dragOffset = actorBeingDragged->getWorldPos() - worldPt;
			executeGlyphHandler(*this, *actorBeingDragged, "onDrag");
		}
	}

	// If we have a clicked inventory item and haven't started dragging yet
	if (clickedInventorySlot >= 0 && !actorBeingDragged)
	{
		f32 distMoved = clickStartPos.distance(rScreenPt);
		if (distMoved > dragThreshold)
		{ // Threshold exceeded, start dragging inventory item
			if (clickedInventorySlot < (i32)inventoryItems.size() && inventoryItems[clickedInventorySlot])
			{
				observer_ptr<Glyph> item = inventoryItems[clickedInventorySlot];
				actorBeingDragged = item;
				draggedFromInventory = true;
				draggedFromInventorySlot = clickedInventorySlot;
				inventoryDragInProgress = true;

				// For inventory drags, dragOffset is screen-based (item screen offset from mouse)
				// We'll position the dragged item at the mouse cursor
				dragOffset = f32Point(0, 0);

				// Restore original size when dragging out
				auto it_size = inventoryOriginalSizes.find(item.get());
				if (it_size != inventoryOriginalSizes.end())
				{
					item->setSize(it_size->second.width, it_size->second.height);
				}

				inventoryItems[clickedInventorySlot] = nullptr; // Remove from inventory slot

				executeGlyphHandler(*this, *item, "onDrag");
			}
			clickedInventorySlot = -1;
		}
	}
}

bool World::handleMouseUp(const f32Point& rScreenPt, i32 numTaps)
{
	bool retVal = false;
	observer_ptr<Pod> pInventoryPod = findFirstSlotPod();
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
			const Pod& rPod = pods[podIndex];
			if (rPod.definedInMap && rPod.isExpanded)
			{
				f32Rectangle podRect = rPod.getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
				if (podRect.contains(rScreenPt))
					podCapturedOnUp = true;
			}
		}

		if (!inventoryDragInProgress && !actorBeingDragged)
		{
			bool insideAnyPod = false;
			bool anyExpanded = false;
			for (uindex i = 0; i < pods.size(); ++i)
			{
				if (pods[i].definedInMap)
				{
					f32Rectangle podRect = pods[i].getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
					if (podRect.contains(rScreenPt))
						insideAnyPod = true;
					if (pods[i].isExpanded)
						anyExpanded = true;
				}
			}
			if (!insideAnyPod && anyExpanded)
			{
				for (uindex i = 0; i < pods.size(); ++i)
				{
					if (pods[i].definedInMap && pods[i].isExpanded)
					{
						pods[i].isExpanded = false;
						executePodHandler(pods[i], "onPodClose");
					}
				}
				inventoryOpen = false;
				clickedActor = nullptr;
				clickedInventorySlot = -1;
				actorBeingDragged = nullptr;
				retVal = true;
			}
		}

		// If we clicked an actor but didn't drag (threshold not exceeded), treat it as a tap
		if (clickedActor && !actorBeingDragged && !podCapturedOnDown && !podCapturedOnUp)
		{
			retVal = clickedActor->onTap(numTaps);
		}

		// Always clear clickedActor at the end
		clickedActor = nullptr;

		// If we clicked an inventory item but didn't drag, treat it as a tap
		if (clickedInventorySlot >= 0 && !actorBeingDragged)
		{
			retVal = true;
			// Item was clicked but not dragged far enough - call onTap
			if (clickedInventorySlot < (i32)inventoryItems.size() && inventoryItems[clickedInventorySlot])
			{
				// Item is still in its slot (wasn't started to be dragged)
				observer_ptr<Glyph> item = inventoryItems[clickedInventorySlot];
				item->onTap(numTaps);
			}
			clickedInventorySlot = -1;
		}

		if (actorBeingDragged)
		{ // If dragging an item, handle drop
			observer_ptr<Glyph> dragged = actorBeingDragged;
			bool draggedItemFromInventory = draggedFromInventory;
			bool droppedIntoInventory = false;
			actorBeingDragged = nullptr;
			podHoverTimer = 0.0f;

			// Check if dropped over inventory pod icon (even if retracted)
			f32Rectangle podRect;
			if (pInventoryPod)
				podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
			f32Point iconPosInPod = f32Point(0, 0);

			bool droppedOnIcon = false;
			if (pInventoryPod)
			{
				if (pInventoryPod->corner == PodCorner::TopRight)
					iconPosInPod = f32Point(0, podRect.h - pInventoryPod->iconSize);
				else if (pInventoryPod->corner == PodCorner::TopLeft)
					iconPosInPod = f32Point(podRect.w - pInventoryPod->iconSize, podRect.h - pInventoryPod->iconSize);
				else if (pInventoryPod->corner == PodCorner::BottomLeft)
					iconPosInPod = f32Point(podRect.w - pInventoryPod->iconSize, 0);
				f32Rectangle iconRectLogical(podRect.x + iconPosInPod.x, podRect.y + iconPosInPod.y, pInventoryPod->iconSize, pInventoryPod->iconSize);
				droppedOnIcon = iconRectLogical.contains(rScreenPt);
			}

			if (!retVal && dragged)
			{
				std::string targetPodName;
				i32 targetSlotIndex = -1;
				if (pickPodSlotAtPoint(rScreenPt, targetPodName, targetSlotIndex) && targetSlotIndex >= 0)
				{
					observer_ptr<Pod> pTargetPod = findPod(targetPodName);
					if (pTargetPod && targetSlotIndex < (i32)pTargetPod->slots.size())
					{
						const Pod::Slot& rTargetSlot = pTargetPod->slots[(uindex)targetSlotIndex];
						for (uindex invIndex = 0; invIndex < inventoryItems.size() && !retVal; ++invIndex)
						{
							observer_ptr<Glyph> pOccupant = inventoryItems[invIndex];
							if (pOccupant && pOccupant != dragged)
							{
								std::string occupantContainer = pOccupant->props.get("container");
								if (occupantContainer == rTargetSlot.name)
									retVal = pOccupant->onDrop(dragged);
							}
						}
						if (!retVal && assignActorToPodSlot(dragged, targetPodName, targetSlotIndex))
						{
							retVal = true;
						}
						if (retVal)
							droppedIntoInventory = true;
					}
				}
			}

			if (pInventoryPod && pInventoryPod->isExpanded)
			{
				observer_ptr<Glyph> podTargetActor = pickInventoryActorAtPoint(rScreenPt);
				if (podTargetActor && podTargetActor != dragged && podTargetActor->onDrop(dragged))
				{
					retVal = true;
					droppedIntoInventory = true;
				}
			}

			// Check if dropped into inventory (or on icon)
			if (pInventoryPod && (inventoryOpen || droppedOnIcon))
			{
				i32 slotIndex = findInventorySlotAtPoint(rScreenPt);
				i32 maxSlots = pInventoryPod->getInventorySlotCount();

				// If dropped on icon or in a slot, place it there
				if (droppedOnIcon || slotIndex >= 0)
				{
					i32 targetSlot = -1;

					if (!droppedOnIcon && slotIndex >= 0)
					{
						// Check if the slot at drop point is occupied
						bool slotOccupied = false;
						if (slotIndex < (i32)inventoryItems.size() && inventoryItems[slotIndex])
							slotOccupied = true;

						if (slotOccupied)
						{
							// Slot occupied, find first available
							for (i32 i = 0; i < maxSlots; ++i)
							{
								if (targetSlot < 0 && (i >= (i32)inventoryItems.size() || !inventoryItems[i]))
								{
									targetSlot = i;
								}
							}
						}
						else
						{
							// Slot is empty, use it
							targetSlot = slotIndex;
						}
					}
					else
					{
						// Dropped on icon, find first available slot
						for (i32 i = 0; i < maxSlots; ++i)
						{
							if (targetSlot < 0 && (i >= (i32)inventoryItems.size() || !inventoryItems[i]))
							{
								targetSlot = i;
							}
						}
					}

					if (targetSlot >= 0 && targetSlot < maxSlots)
					{
						bool slotAcceptsDrop = true;
						bool slotResizeRequested = false;
						std::string acceptedByName = "inventory";
						if (!pInventoryPod->slots.empty() && targetSlot < (i32)pInventoryPod->slots.size())
						{
							const Pod::Slot& rSlot = pInventoryPod->slots[targetSlot];
							if (!rSlot.name.empty())
								acceptedByName = rSlot.name;
							std::string dropHandler = getPodSlotDropHandler(rSlot);
							if (!dropHandler.empty())
							{
								PodAcceptConfig acceptCfg = parsePodAccept(dropHandler, dragged->getName());
								slotAcceptsDrop = acceptCfg.matches;
								slotResizeRequested = acceptCfg.resize;
							}
						}

						if (!slotAcceptsDrop)
						{
							targetSlot = -1;
						}
					}

					if (targetSlot >= 0 && targetSlot < maxSlots)
					{
						bool slotResizeRequested = false;
						std::string acceptedByName = "inventory";
						if (!pInventoryPod->slots.empty() && targetSlot < (i32)pInventoryPod->slots.size())
						{
							const Pod::Slot& rSlot = pInventoryPod->slots[targetSlot];
							if (!rSlot.name.empty())
								acceptedByName = rSlot.name;
							std::string dropHandler = getPodSlotDropHandler(rSlot);
							if (!dropHandler.empty())
							{
								PodAcceptConfig acceptCfg = parsePodAccept(dropHandler, dragged->getName());
								slotResizeRequested = acceptCfg.resize;
							}
						}

						// Pad with nullptrs if needed to reach target slot
						while ((i32)inventoryItems.size() < targetSlot)
						{
							inventoryItems.push_back(nullptr);
						}

						// Insert at the target slot
						if ((i32)inventoryItems.size() == targetSlot)
						{
							inventoryItems.push_back(dragged);
						}
						else
						{
							inventoryItems[targetSlot] = dragged;
						}

						observer_ptr<Location> pDraggedLocation = dragged->getLocation();
						if (pDraggedLocation)
						{
							dragged->props.setBool("glyphWindupRevealed", false);
							dragged->props.setBool("toggled", false);
							dragged->setHidden(false);
						}

						observer_ptr<Glyph> pBookshelf = pDraggedLocation ? pDraggedLocation->findActor("glyphBookshelf") : nullptr;
						if (pBookshelf)
						{
							pBookshelf->props.setBool("glyphBookRevealed", false);
							pBookshelf->props.setBool("toggled", false);
							pBookshelf->onPlace();
						}

						// Store original size and resize to fit inventory slot
						inventoryOriginalSizes[dragged.get()] = f32Size(dragged->getWidth(), dragged->getHeight());
						f32Size slotSize(48.0f, 48.0f);
						if (!pInventoryPod->slots.empty() && targetSlot >= 0 && targetSlot < (i32)pInventoryPod->slots.size())
							slotSize = f32Size(pInventoryPod->slots[targetSlot].bounds.w, pInventoryPod->slots[targetSlot].bounds.h);
						if (slotResizeRequested)
							dragged->setSize(slotSize.width, slotSize.height);
						dragged->props.set("container", acceptedByName);
						if (currentLocation)
							dragged->props.set("location", currentLocation->getName());

						retVal = true;
						droppedIntoInventory = true;
					}
				}
			}

			if (!retVal && currentLocation)
			{
				// Check if dropped onto another actor in current room
				f32Point worldPt = camera.screenToWorld(rScreenPt);
				std::vector<observer_ptr<Glyph>> allActors = currentLocation->getAllActors();
				for (uindex i = 0; (i < allActors.size()) && !retVal; ++i)
				{
					observer_ptr<Glyph> a = allActors[i];
					if (a && a != dragged && !a->isHidden() && !isItemInInventory(a))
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
			{
				// Drop failed: snap back to inventory
				if (draggedItemFromInventory)
				{
					// Put item back in inventory at the slot it came from
					if (draggedFromInventorySlot >= 0 && draggedFromInventorySlot < (i32)inventoryItems.size())
					{
						inventoryItems[draggedFromInventorySlot] = dragged;
						f32Size slotSize(48.0f, 48.0f);
						if (pInventoryPod && !pInventoryPod->slots.empty() && draggedFromInventorySlot < (i32)pInventoryPod->slots.size())
							slotSize = f32Size(pInventoryPod->slots[draggedFromInventorySlot].bounds.w, pInventoryPod->slots[draggedFromInventorySlot].bounds.h);
						dragged->setSize(slotSize.width, slotSize.height);
					}
					draggedFromInventory = false;
					draggedFromInventorySlot = -1;
				}
				else
				{
					// Was in world, snap back to original position
					dragged->setPos(dragged->getOrgPos());
				}

				for (uindex i = 0; i < pods.size(); ++i)
				{
					if (pods[i].definedInMap && pods[i].isExpanded)
					{
						pods[i].isExpanded = false;
						executePodHandler(pods[i], "onPodClose");
					}
				}
				inventoryOpen = false;
				retVal = true;
			}

			if (draggedItemFromInventory)
			{
				if (droppedIntoInventory)
				{
					bool wasExpanded = pInventoryPod ? pInventoryPod->isExpanded : false;
					if (pInventoryPod)
						pInventoryPod->isExpanded = true;
					inventoryOpen = true;
					if (pInventoryPod && pInventoryPod->isExpanded != wasExpanded)
						executePodHandler(*pInventoryPod, "onPodOpen");
				}
				else
				{
					bool wasExpanded = pInventoryPod ? pInventoryPod->isExpanded : false;
					if (pInventoryPod)
						pInventoryPod->isExpanded = false;
					inventoryOpen = false;
					if (pInventoryPod && pInventoryPod->isExpanded != wasExpanded)
						executePodHandler(*pInventoryPod, "onPodClose");
				}
			}
			inventoryDragInProgress = false;

			executeGlyphHandler(*this, *dragged, "onDrop");
		}
		else if (!retVal && !podCapturedOnDown && !podCapturedOnUp && currentLocation && !camera.isTransitioning())
		{ // Standard Tap / Click
			bool noteVisible = noteAnchorActor && !activeNotes.empty();
			if (noteVisible)
			{
				hideNoteBubble();
				retVal = true;
			}
			else
			{
				observer_ptr<Glyph> closestActor = findActorAtPoint(rScreenPt);

				if (closestActor)
				{
					retVal = closestActor->onTap(numTaps);
				}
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
		if (pods[i].definedInMap)
			pods[i].update(dt);

	observer_ptr<Pod> pInventoryPod = findFirstSlotPod();
	inventoryOpen = pInventoryPod ? pInventoryPod->isExpanded : false;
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
		{ // 2. Draw Location Actors (pre-order so parents render before children)
			for (observer_ptr<Glyph> a : currentLocation->getAllActors())
			{
				if (a && !a->isHidden() && !isItemInInventory(a) && a != actorBeingDragged)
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

					if (a == selectedActor)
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
			if (pods[i].definedInMap)
				pods[i].render(pRenderer, camera.getViewportWidth(), camera.getViewportHeight(), dpiScale);

		if (selectedActor && isItemInInventory(selectedActor))
		{
			f32Rectangle slotBounds;
			if (getInventoryActorScreenBounds(selectedActor, slotBounds))
			{
				f32Rectangle screenBounds = slotBounds;
				screenBounds.x *= dpiScale;
				screenBounds.y *= dpiScale;
				screenBounds.w *= dpiScale;
				screenBounds.h *= dpiScale;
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
		else if (!clickedPodName.empty() && clickedPodSlot >= 0)
		{
			f32Rectangle slotBounds;
			if (getPodSlotScreenBounds(clickedPodName, clickedPodSlot, slotBounds))
			{
				f32Rectangle screenBounds = slotBounds;
				screenBounds.x *= dpiScale;
				screenBounds.y *= dpiScale;
				screenBounds.w *= dpiScale;
				screenBounds.h *= dpiScale;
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

		if (actorBeingDragged)
		{ // 5. Draw Glyph Being Dragged (Ceiling layer under mouse)
			f32 w = actorBeingDragged->getWidth() * camera.getScale();
			f32 h = actorBeingDragged->getHeight() * camera.getScale();

			f32Point dragPosLogical;
			if (draggedFromInventory)
			{
				// For inventory drags, dragOffset is in screen space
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
			if (actorBeingDragged->isDrawBackground())
				Glyph::renderCachedBlankBackground(dragBounds, 0.9f);

			Glyph::renderCachedGlyph(actorBeingDragged->getActiveGlyph(), dragBounds, actorBeingDragged->getRotation(), actorBeingDragged->isFlipHoriz(), actorBeingDragged->isFlipVert(), 0.9f, actorBeingDragged->props.get("tint"));
		}
	}
}

i32 World::findInventorySlotAtPoint(const f32Point& rScreenPt) const
{
	i32 retVal = -1;
	observer_ptr<const Pod> pInventoryPod = findFirstSlotPod();
	if (pInventoryPod && inventoryOpen)
	{
		f32Rectangle podRect = pInventoryPod->getPodRect(camera.getViewportWidth(), camera.getViewportHeight());
		if (!pInventoryPod->slots.empty())
		{
			for (uindex i = 0; i < pInventoryPod->slots.size() && retVal < 0; ++i)
			{
				const Pod::Slot& rSlot = pInventoryPod->slots[i];
				f32Rectangle slotRect(podRect.x + rSlot.bounds.x, podRect.y + rSlot.bounds.y, rSlot.bounds.w, rSlot.bounds.h);
				if (slotRect.contains(rScreenPt))
					retVal = (i32)i;
			}
		}
		else if (pInventoryPod->inventoryCols > 0 && pInventoryPod->inventoryRows > 0)
		{
			f32 slotSize = 44.0f;
			f32 gap = 12.0f;
			f32 padding = 16.0f;
			f32 startX = podRect.x + padding;
			f32 startY = podRect.y + padding;

			if (pInventoryPod->corner == PodCorner::TopRight || pInventoryPod->corner == PodCorner::BottomRight)
			{
				startX = podRect.x + pInventoryPod->iconSize + gap;
			}

			for (i32 r = 0; r < pInventoryPod->inventoryRows && retVal < 0; ++r)
			{
				for (i32 c = 0; c < pInventoryPod->inventoryCols && retVal < 0; ++c)
				{
					f32 sx = startX + c * (slotSize + gap);
					f32 sy = startY + r * (slotSize + gap);
					f32Rectangle slotRect(sx, sy, slotSize, slotSize);
					if (slotRect.contains(rScreenPt))
						retVal = r * pInventoryPod->inventoryCols + c;
				}
			}
		}
	}

	return retVal;
}

void World::renderNoteBubble(SDL_Renderer* pRenderer)
{
	if (noteAnchorActor && !activeNotes.empty())
	{
		f32 dpiScale = camera.getDpiScale();
		f32Point anchorScreen = camera.worldToScreen(noteAnchorActor->getWorldPos());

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
			f32 bubbleY = anchorScreen.y - (noteAnchorActor->getHeight() * camera.getScale() * 0.5f) - bubbleH - 12.0f;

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
			f32 bubbleY = anchorScreen.y - (noteAnchorActor->getHeight() * camera.getScale() * 0.5f) - totalH - 12.0f;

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
