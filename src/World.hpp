#pragma once
/*
 * World
 *
 * Central game/session state coordinator.  World owns all loaded Locations,
 * Pods, the active camera, note-bubble state, and the currently clicked or
 * dragged Glyph references.
 *
 * World delegates location and glyph behavior to Location/Glyph, XML loading
 * to IqXmlLoader, resource lookup to the cache services, and mouse state
 * transitions to its handleMouse* methods.
 */

#include "Camera.hpp"
#include "Pod.hpp"
#include "iqfwd.hpp"
#include "pch.hpp"

struct World
{
	enum struct EditFocus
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
	observer_ptr<Glyph> glyphBeingDragged;
	f32Point dragOffset;
	bool draggedFromPod = false;
	f32Point mouseScreenPos;
	observer_ptr<Glyph> clickedGlyph;
	observer_ptr<Glyph> selectedGlyph;
	observer_ptr<Location> selectedLocation;
	bool worldOverview = false;
	std::string pendingWorldLoad;
	f32Point clickStartPos;
	f32 dragThreshold = 10.0f; // pixels
	observer_ptr<Glyph> noteAnchorGlyph;
	std::vector<std::string> activeNotes;
	f32 noteTimer = 0.0f;
	bool podPointerCaptured = false;
	std::unordered_map<std::string, std::vector<observer_ptr<Glyph>>> podItems;
	std::unordered_map<Glyph*, f32Size> podOriginalSizes;
	std::vector<std::unique_ptr<Pod>> pods;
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

	observer_ptr<Pod> findPod(const std::string& rName);
	observer_ptr<const Pod> findPod(const std::string& rName) const;
	std::vector<std::unique_ptr<Pod>>& getPods() { return pods; }
	const std::vector<std::unique_ptr<Pod>>& getPods() const { return pods; }

	bool handleMouseDown(const f32Point& rScreenPt);
	bool handleMouseUp(const f32Point& rScreenPt, i32 numTaps = 1);
	void handleMouseMove(const f32Point& rScreenPt);
	observer_ptr<Glyph> pickGlyphAtPoint(const f32Point& rScreenPt) const;
	observer_ptr<Glyph> pickPodGlyphAtPoint(const f32Point& rScreenPt) const;
	bool detachGlyphFromPod(const observer_ptr<Glyph> pGlyph, bool restoreSize = true);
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
	void executePodHandler(Pod& rPod, const std::string& rPropName);
	void executeLocationHandler(Location& rLocation, const std::string& rPropName);
	bool executeGlyphHandler(Glyph& rGlyph, const std::string& rPropName);
	observer_ptr<Glyph> findGlyphAtPoint(const f32Point& rScreenPt) const;
	void renderNoteBubble(SDL_Renderer* pRenderer);
};
