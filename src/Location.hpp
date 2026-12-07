#pragma once
/*
 * Location
 *
 * Represents one room/location in a game world.  Location owns its Actor
 * objects, local property dictionary, bounds, background rendering state,
 * and room-local lifecycle operations.
 *
 * World owns the collection of locations and routes transitions, reversions,
 * and actor placement through this room abstraction.
 */

#include "Actor.hpp"
#include "pch.hpp"
class World;

struct Location
{
	std::string id;
	std::string name;
	observer_ptr<World> pWorld;
	PropertyDictionary props;
	f32Rectangle bounds;
	std::vector<std::unique_ptr<Actor>> actors;

	Location(const std::string& rName, observer_ptr<World> pWorld);
	~Location();

	std::string getId() const { return id.empty() ? name : id; }
	void setId(const std::string& rId) { id = rId; }
	std::string getName() const { return name; }
	void setName(const std::string& rName) { name = rName; }
	observer_ptr<World> getWorld() const { return pWorld; }

	PropertyDictionary& getProps() { return props; }
	const PropertyDictionary& getProps() const { return props; }

	f32Rectangle getBounds() const { return bounds; }
	void setBounds(const f32Rectangle& rBounds) { bounds = rBounds; }
	f32Point getOrigin() const { return { props.getFloat("x", bounds.x), props.getFloat("y", bounds.y) }; }

	const std::vector<std::unique_ptr<Actor>>& getActors() const { return actors; }
	std::vector<std::unique_ptr<Actor>>& getActors() { return actors; }
	std::vector<observer_ptr<Actor>> getAllActors() const;

	void addActor(std::unique_ptr<Actor> pActor);
	observer_ptr<Actor> findActor(const std::string& rName) const;
	std::unique_ptr<Actor> removeActor(observer_ptr<Actor> pActor);
	void takeActor(observer_ptr<Actor> pActor);
	bool reparentActor(observer_ptr<Actor> pActor, observer_ptr<Actor> pNewParent);

	Color getBackgroundColor() const;
	void revert();
	void render(SDL_Renderer* pRenderer, f32 alpha = 1.0f);
};

inline Location::Location(const std::string& rName, observer_ptr<World> pWorld) :
    id(rName), name(rName), pWorld(pWorld)
{
}

inline Location::~Location() = default;

inline void collectActorsPreOrder(const std::vector<std::unique_ptr<Actor>>& rList, std::vector<observer_ptr<Actor>>& rOut)
{
	for (const auto& pActor : rList)
	{
		if (pActor)
		{
			rOut.push_back(pActor.get());
			collectActorsPreOrder(pActor->getChildren(), rOut);
		}
	}
}

inline std::vector<observer_ptr<Actor>> Location::getAllActors() const
{
	std::vector<observer_ptr<Actor>> all;
	collectActorsPreOrder(actors, all);
	return all;
}

inline void Location::addActor(std::unique_ptr<Actor> pActor)
{
	if (pActor)
	{
		pActor->setParent(nullptr);
		pActor->setLocation(this);
		pActor->props.set("container", name);
		actors.push_back(std::move(pActor));
	}
}

inline observer_ptr<Actor> Location::findActor(const std::string& rName) const
{
	observer_ptr<Actor> retVal;
	if (!rName.empty())
	{
		std::vector<observer_ptr<Actor>> all = getAllActors();
		for (observer_ptr<Actor> pActor : all)
		{
			if (pActor && (pActor->getId() == rName || pActor->getName() == rName))
			{
				retVal = pActor;
				break;
			}
		}

		if (!retVal)
		{
			for (observer_ptr<Actor> pActor : all)
			{
				if (pActor)
				{
					const std::string& rActorName = pActor->getName();
					bool sizeMatch = rActorName.size() == rName.size();
					bool caseInsensitiveMatch = sizeMatch && std::equal(rActorName.begin(), rActorName.end(), rName.begin(), [](char c1, char c2) {
						return std::tolower((unsigned char)c1) == std::tolower((unsigned char)c2);
					});

					if (caseInsensitiveMatch)
					{
						retVal = pActor;
						break;
					}
				}
			}
		}
	}
	return retVal;
}

inline std::unique_ptr<Actor> Location::removeActor(observer_ptr<Actor> pTarget)
{
	auto it = std::find_if(actors.begin(), actors.end(),
	    [pTarget](const std::unique_ptr<Actor>& pActor) { return pActor.get() == pTarget.get(); });

	std::unique_ptr<Actor> taken;
	if (it != actors.end())
	{
		taken = std::move(*it);
		actors.erase(it);
		taken->setParent(nullptr);
		taken->setLocation(nullptr);
	}
	else
	{
		for (const auto& pActor : actors)
		{
			if (pActor)
			{
				taken = pActor->removeChild(pTarget);
				if (taken)
				{
					taken->setLocation(nullptr);
					break;
				}
			}
		}
	}
	return taken;
}

inline bool Location::reparentActor(observer_ptr<Actor> pActor, observer_ptr<Actor> pNewParent)
{
	if (!pActor || pActor == pNewParent)
		return false;
	if (pNewParent && pNewParent->isDescendantOf(pActor))
		return false;
	if (pActor->getParent() == pNewParent)
		return false;

	f32Point savedWorldPos = pActor->getWorldPos();
	std::unique_ptr<Actor> owned = removeActor(pActor);
	if (!owned)
		return false;

	observer_ptr<Actor> pMoved = owned.get();
	if (pNewParent)
		pNewParent->addChild(std::move(owned));
	else
		addActor(std::move(owned));

	pMoved->setWorldPos(savedWorldPos);
	return true;
}

inline void Location::takeActor(observer_ptr<Actor> pActor)
{
	if (pActor)
	{
		observer_ptr<Location> pOldLoc = pActor->getLocation();
		if (pOldLoc != this)
		{
			if (pOldLoc)
			{
				std::unique_ptr<Actor> pPtr = pOldLoc->removeActor(pActor);
				if (pPtr)
					addActor(std::move(pPtr));
			}
		}
	}
}

inline Color Location::getBackgroundColor() const
{
	std::string rHex = props.get("colorBackground");
	Color retVal = { 15, 15, 20, 255 };
	if (!rHex.empty())
		retVal = Color::fromHex(rHex, { 15, 15, 20, 255 });
	return retVal;
}

inline void Location::revert()
{
	props.revert();
	std::vector<observer_ptr<Actor>> all = getAllActors();
	for (observer_ptr<Actor> pActor : all)
		if (pActor)
			pActor->props.revert();
	for (observer_ptr<Actor> pActor : all)
		if (pActor)
			pActor->onPlace();
}

inline void Location::render(SDL_Renderer* pRenderer, f32 alpha)
{
	for (observer_ptr<Actor> pActor : getAllActors())
		if (pActor)
			pActor->render(pRenderer, alpha);
}
