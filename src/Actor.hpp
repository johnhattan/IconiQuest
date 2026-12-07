#pragma once
/*
 * Actor
 *
 * Base runtime representation for an interactive map object.  Actor owns or
 * carries transient size, position/property deltas, reveal/toggle behavior,
 * drag state, and glyph rendering information while Location owns lifetime.
 *
 * Virtual onPlace(), onTap(), and onDrop() hooks allow map behavior to be
 * expressed in IconiQuest XML properties and implemented by location-specific logic.
 * Pointer relationships to Location and World are observational, not owning.
 */

#include "pch.hpp"

class Location;
class World;

struct Actor
{
	std::string id;
	std::string name;
	observer_ptr<Location> pLocation;
	observer_ptr<Actor> pParent;
	std::vector<std::unique_ptr<Actor>> children;
	PropertyDictionary props;
	f32Rectangle bounds;

	Actor(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos, const f32Size& rSize);
	Actor(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos) : Actor(rName, pLocation, rPos, f32Size(48.0f, 48.0f)) {}
	Actor(const std::string& rName, observer_ptr<Location> pLocation) : Actor(rName, pLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f)) {}

	virtual ~Actor() = default;

	std::string getId() const { return id.empty() ? name : id; }
	void setId(const std::string& rId) { id = rId; }
	std::string getName() const { return name; }
	void setName(const std::string& rName) { name = rName; }

	observer_ptr<Location> getLocation() const { return pLocation; }
	void setLocation(observer_ptr<Location> pLoc);

	observer_ptr<Actor> getParent() const { return pParent; }
	void setParent(observer_ptr<Actor> pParentActor) { pParent = pParentActor; }
	const std::vector<std::unique_ptr<Actor>>& getChildren() const { return children; }
	std::vector<std::unique_ptr<Actor>>& getChildren() { return children; }

	void addChild(std::unique_ptr<Actor> pChild);
	std::unique_ptr<Actor> removeChild(observer_ptr<Actor> pTarget);
	observer_ptr<Actor> findChild(const std::string& rName) const;
	bool isDescendantOf(observer_ptr<Actor> pAncestor) const;

	PropertyDictionary& getProps() { return props; }
	const PropertyDictionary& getProps() const { return props; }

	f32Point getPos() const;
	void setPos(const f32Point& rPos);
	f32Point getWorldPos() const;
	void setWorldPos(const f32Point& rWorldPos);
	void animateTo(const f32Point& rTarget, f32 duration, const std::string& rEasing = "linear");
	f32Point getOrgPos() const { return bounds.getPosition(); }

	f32 getWidth() const;
	f32 getHeight() const;
	void setSize(f32 w, f32 h);

	f32Rectangle getBounds() const;
	bool isHidden() const;
	void setHidden(bool hidden);

	bool isDraggable() const;
	bool isDrawBackground() const;
	std::string getActiveGlyph() const;

	std::vector<std::string> getRevealActors() const;
	std::vector<std::string> getRevealActorsSync() const;
	std::vector<std::string> getAllRevealTargets() const;
	bool isRevealer() const;

	f32 getRotation() const;
	bool isFlipHoriz() const;
	bool isFlipVert() const;

	virtual void onPlace();
	virtual bool onTap(i32 numTaps = 1);
	virtual bool onDrop(observer_ptr<Actor> pDroppedActor);

	void render(SDL_Renderer* pRenderer, f32 alpha = 1.0f);
};
