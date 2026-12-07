#pragma once
/*
 * World
 *
 * Central game/session state coordinator.  World owns all loaded Locations,
 * the active camera, pod UI state, inventory items, note-bubble state, and
 * the currently clicked or dragged Actor references.
 *
 * World delegates location and actor behavior to Location/Actor, XML loading
 * to IqXmlLoader, resource lookup to the cache services, and mouse state
 * transitions to its handleMouse* methods.
 */

#include "Actor.hpp"
#include "Camera.hpp"
#include "Location.hpp"
#include "Pod.hpp"
#include "SDL3_gfxPrimitives.h"
#include "pch.hpp"

struct World
{
	std::string worldPath;
	std::string assetsDir;
	std::string gameAssetsRoot;
	std::string currentGame = "_default";
	PropertyDictionary props;
	std::vector<std::unique_ptr<Location>> locations;
	observer_ptr<Location> currentLocation;
	observer_ptr<Location> startLocation;
	Camera camera;
	observer_ptr<Actor> actorBeingDragged;
	f32Point dragOffset;
	bool draggedFromInventory = false;
	i32 draggedFromInventorySlot = -1;
	f32Point mouseScreenPos;
	observer_ptr<Actor> clickedActor;
	observer_ptr<Actor> selectedActor;
	observer_ptr<Location> selectedLocation;
	bool worldOverview = false;
	std::string pendingWorldLoad;
	i32 clickedInventorySlot = -1;
	f32Point clickStartPos;
	f32 dragThreshold = 10.0f; // pixels
	f32 podHoverTimer = 0.0f;
	f32 podAutoExpandDelay = 0.5f; // seconds
	observer_ptr<Actor> noteAnchorActor;
	std::vector<std::string> activeNotes;
	f32 noteTimer = 0.0f;
	bool inventoryOpen = false;
	bool inventoryDragInProgress = false;
	std::vector<observer_ptr<Actor>> inventoryItems;
	std::unordered_map<Actor*, f32Size> inventoryOriginalSizes;
	Pod settingsPod;
	Pod inventoryPod;

	World();
	~World();

	bool load(const std::string& rWorldPath, const std::string& rAssetsDir);
	bool save();

	PropertyDictionary& getProps() { return props; }
	const PropertyDictionary& getProps() const { return props; }

	const std::vector<std::unique_ptr<Location>>& getLocations() const { return locations; }
	std::vector<std::unique_ptr<Location>>& getLocations() { return locations; }

	void addLocation(std::unique_ptr<Location> pLoc);
	observer_ptr<Location> findLocation(const std::string& rName) const;
	observer_ptr<Location> getCurrentLocation() const { return currentLocation; }

	void changeLocation(const std::string& rName, f32 transitionTime = 0.75f, const std::string& rEasing = "linear");
	void switchGame(const std::string& rGameName, f32 transitionTime = 0.75f, const std::string& rEasing = "linear");
	void revertWorld();
	void revertCurrentLocation();

	Camera& getCamera() { return camera; }
	const Camera& getCamera() const { return camera; }

	void showNoteBubble(observer_ptr<Actor> pAnchor, const std::vector<std::string>& rNotes, f32 duration = 4.0f);
	void hideNoteBubble();

	bool isInventoryOpen() const { return inventoryOpen; }
	void toggleInventory() { inventoryOpen = !inventoryOpen; }
	void openInventory(bool open) { inventoryOpen = open; }
	bool isItemInInventory(const observer_ptr<Actor> pActor) const;

	bool handleMouseDown(const f32Point& rScreenPt);
	bool handleMouseUp(const f32Point& rScreenPt, i32 numTaps = 1);
	void handleMouseMove(const f32Point& rScreenPt);
	observer_ptr<Actor> pickActorAtPoint(const f32Point& rScreenPt) const;

	void update(f32 dt);
	void render(SDL_Renderer* pRenderer);
	f32Rectangle computeWorldBounds() const;

	void setGameAssetsRoot(const std::string& rRoot) { gameAssetsRoot = rRoot; }
	void setCurrentGame(const std::string& rGame) { currentGame = rGame; }
	const std::string& getCurrentGame() const { return currentGame; }

private:
	bool mousePressed = false;
	i32 findInventorySlotAtPoint(const f32Point& rScreenPt) const;
	observer_ptr<Actor> findActorAtPoint(const f32Point& rScreenPt) const;
	void renderNoteBubble(SDL_Renderer* pRenderer);
};
