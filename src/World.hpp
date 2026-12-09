#pragma once
/*
 * World
 *
 * Central game/session state coordinator.  World owns all loaded Locations,
 * the active camera, pod UI state, slotted pod items, note-bubble state, and
 * the currently clicked or dragged Glyph references.
 *
 * World delegates location and actor behavior to Location/Glyph, XML loading
 * to IqXmlLoader, resource lookup to the cache services, and mouse state
 * transitions to its handleMouse* methods.
 */

#include "Camera.hpp"
#include "Glyph.hpp"
#include "Location.hpp"
#include "Pod.hpp"
#include "SDL3_gfxPrimitives.h"
#include "pch.hpp"

struct World
{
	enum class EditFocus
	{
		None,
		World,
		Pod
	};

	std::string worldPath;
	std::string assetsDir;
	std::string gameAssetsRoot;
	std::string currentGame = "_default";
	PropertyDictionary props;
	std::vector<std::unique_ptr<Location>> locations;
	observer_ptr<Location> currentLocation;
	observer_ptr<Location> startLocation;
	Camera camera;
	observer_ptr<Glyph> actorBeingDragged;
	f32Point dragOffset;
	bool draggedFromInventory = false;
	i32 draggedFromInventorySlot = -1;
	std::vector<observer_ptr<Glyph>> inventoryItems;
	std::unordered_map<Glyph*, f32Size> inventoryOriginalSizes;
	i32 clickedInventorySlot = -1;
	bool inventoryOpen = false;
	bool inventoryDragInProgress = false;
	bool draggedFromPod = false;
	i32 draggedFromPodSlot = -1;
	std::string draggedFromPodName;
	f32Point mouseScreenPos;
	observer_ptr<Glyph> clickedActor;
	observer_ptr<Glyph> selectedActor;
	observer_ptr<Location> selectedLocation;
	bool worldOverview = false;
	std::string pendingWorldLoad;
	i32 clickedPodSlot = -1;
	std::string clickedPodName;
	f32Point clickStartPos;
	f32 dragThreshold = 10.0f; // pixels
	f32 podHoverTimer = 0.0f;
	f32 podAutoExpandDelay = 0.5f; // seconds
	observer_ptr<Glyph> noteAnchorActor;
	std::vector<std::string> activeNotes;
	f32 noteTimer = 0.0f;
	bool podSlotDragInProgress = false;
	bool podPointerCaptured = false;
	std::unordered_map<std::string, std::vector<observer_ptr<Glyph>>> podItems;
	std::unordered_map<Glyph*, f32Size> podOriginalSizes;
	std::vector<Pod> pods;
	EditFocus editFocus = EditFocus::None;
	bool editFocusLocked = false;
	std::string editFocusedPodName;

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

	void showNoteBubble(observer_ptr<Glyph> pAnchor, const std::vector<std::string>& rNotes, f32 duration = 4.0f);
	void hideNoteBubble();

	bool isItemInInventory(const observer_ptr<Glyph> pActor) const;
	observer_ptr<Pod> findPod(const std::string& rName);
	observer_ptr<const Pod> findPod(const std::string& rName) const;
	std::vector<Pod>& getPods() { return pods; }
	const std::vector<Pod>& getPods() const { return pods; }

	bool handleMouseDown(const f32Point& rScreenPt);
	bool handleMouseUp(const f32Point& rScreenPt, i32 numTaps = 1);
	void handleMouseMove(const f32Point& rScreenPt);
	observer_ptr<Glyph> pickActorAtPoint(const f32Point& rScreenPt) const;
	observer_ptr<Glyph> pickInventoryActorAtPoint(const f32Point& rScreenPt) const;
	bool pickPodSlotAtPoint(const f32Point& rScreenPt, std::string& rOutPodName, i32& rOutSlotIndex) const;
	bool getInventoryActorScreenBounds(const observer_ptr<Glyph> pActor, f32Rectangle& rOutBounds) const;
	bool moveInventoryActorByScreenDelta(const observer_ptr<Glyph> pActor, const f32Point& rDeltaScreen);
	bool resizeInventoryActorFromScreenRect(const observer_ptr<Glyph> pActor, const f32Rectangle& rScreenRect);
	bool getPodSlotScreenBounds(const std::string& rPodName, i32 slotIndex, f32Rectangle& rOutBounds) const;
	bool movePodSlotByScreenDelta(const std::string& rPodName, i32 slotIndex, const f32Point& rDeltaScreen);
	bool resizePodSlotFromScreenRect(const std::string& rPodName, i32 slotIndex, const f32Rectangle& rScreenRect);
	bool assignActorToPodSlot(const observer_ptr<Glyph> pActor, const std::string& rPodName, i32 slotIndex);
	bool detachActorFromPod(const observer_ptr<Glyph> pActor, bool restoreSize = true);
	void renderEditFocusMask(SDL_Renderer* pRenderer, bool editMode);
	void clearEditFocus();
	void lockEditFocusToWorld();
	void lockEditFocusToPod(const std::string& rPodName);
	bool canEditWorld() const;
	bool canEditPod(const std::string& rPodName) const;

	void update(f32 dt);
	void render(SDL_Renderer* pRenderer);
	f32Rectangle computeWorldBounds() const;

	void setGameAssetsRoot(const std::string& rRoot) { gameAssetsRoot = rRoot; }
	void setCurrentGame(const std::string& rGame) { currentGame = rGame; }
	const std::string& getCurrentGame() const { return currentGame; }

private:
	bool mousePressed = false;
	i32 findInventorySlotForActor(const observer_ptr<Glyph> pActor) const;
	i32 findInventorySlotAtPoint(const f32Point& rScreenPt) const;
	observer_ptr<Pod> findFirstSlotPod();
	observer_ptr<const Pod> findFirstSlotPod() const;
	void executePodHandler(Pod& rPod, const std::string& rPropName);
	observer_ptr<Glyph> findActorAtPoint(const f32Point& rScreenPt) const;
	void renderNoteBubble(SDL_Renderer* pRenderer);
};
