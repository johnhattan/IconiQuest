#pragma once
/*
 * Location
 *
 * Represents one room/location in a game world.  Location owns its Glyph
 * objects, local property dictionary, bounds, background rendering state,
 * and room-local lifecycle operations.
 *
 * World owns the collection of locations and routes transitions, reversions,
 * and actor placement through this room abstraction.
 */

#include "Glyph.hpp"
#include "pch.hpp"
class World;

struct Location
{
	std::string id;
	std::string name;
	observer_ptr<World> pWorld;
	PropertyDictionary props;
	f32Rectangle bounds;
	std::vector<std::unique_ptr<Glyph>> actors;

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

	const std::vector<std::unique_ptr<Glyph>>& getActors() const { return actors; }
	std::vector<std::unique_ptr<Glyph>>& getActors() { return actors; }
	std::vector<observer_ptr<Glyph>> getAllActors() const;

	void addActor(std::unique_ptr<Glyph> pActor);
	observer_ptr<Glyph> findActor(const std::string& rName) const;
	std::unique_ptr<Glyph> removeActor(observer_ptr<Glyph> pActor);
	void takeActor(observer_ptr<Glyph> pActor);
	bool reparentActor(observer_ptr<Glyph> pActor, observer_ptr<Glyph> pNewParent);

	Color getBackgroundColor() const;
	void revert();
	void render(SDL_Renderer* pRenderer, f32 alpha = 1.0f);
};

inline Location::Location(const std::string& rName, observer_ptr<World> pWorld) :
    id(rName), name(rName), pWorld(pWorld)
{
}

inline Location::~Location() = default;

inline void collectActorsPreOrder(const std::vector<std::unique_ptr<Glyph>>& rList, std::vector<observer_ptr<Glyph>>& rOut)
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

inline std::vector<observer_ptr<Glyph>> Location::getAllActors() const
{
	std::vector<observer_ptr<Glyph>> all;
	collectActorsPreOrder(actors, all);
	return all;
}

inline void Location::addActor(std::unique_ptr<Glyph> pActor)
{
	if (pActor)
	{
		pActor->setParent(nullptr);
		pActor->setLocation(this);
		pActor->props.set("container", name);
		actors.push_back(std::move(pActor));
	}
}

inline observer_ptr<Glyph> Location::findActor(const std::string& rName) const
{
	observer_ptr<Glyph> retVal;
	if (!rName.empty())
	{
		std::vector<observer_ptr<Glyph>> all = getAllActors();
		for (usize i = 0; i < all.size() && !retVal; ++i)
		{
			observer_ptr<Glyph> pActor = all[i];
			if (pActor && (pActor->getId() == rName || pActor->getName() == rName))
			{
				retVal = pActor;
			}
		}

		if (!retVal)
		{
			for (usize i = 0; i < all.size() && !retVal; ++i)
			{
				observer_ptr<Glyph> pActor = all[i];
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
					}
				}
			}
		}
	}
	return retVal;
}

inline std::unique_ptr<Glyph> Location::removeActor(observer_ptr<Glyph> pTarget)
{
	auto it = std::find_if(actors.begin(), actors.end(),
	    [pTarget](const std::unique_ptr<Glyph>& pActor) { return pActor.get() == pTarget.get(); });

	std::unique_ptr<Glyph> taken;
	if (it != actors.end())
	{
		taken = std::move(*it);
		actors.erase(it);
		taken->setParent(nullptr);
		taken->setLocation(nullptr);
	}
	else
	{
		for (usize i = 0; i < actors.size() && !taken; ++i)
		{
			const auto& pActor = actors[i];
			if (pActor)
			{
				taken = pActor->removeChild(pTarget);
				if (taken)
				{
					taken->setLocation(nullptr);
				}
			}
		}
	}
	return taken;
}

inline bool Location::reparentActor(observer_ptr<Glyph> pActor, observer_ptr<Glyph> pNewParent)
{
	bool retVal = false;
	if (pActor && pActor != pNewParent)
	{
		bool invalidParent = pNewParent && pNewParent->isDescendantOf(pActor);
		bool alreadyParented = pActor->getParent() == pNewParent;
		if (!invalidParent && !alreadyParented)
		{
			f32Point savedWorldPos = pActor->getWorldPos();
			std::unique_ptr<Glyph> owned = removeActor(pActor);
			if (owned)
			{
				observer_ptr<Glyph> pMoved = owned.get();
				if (pNewParent)
					pNewParent->addChild(std::move(owned));
				else
					addActor(std::move(owned));

				pMoved->setWorldPos(savedWorldPos);
				retVal = true;
			}
		}
	}
	return retVal;
}

inline void Location::takeActor(observer_ptr<Glyph> pActor)
{
	if (pActor)
	{
		observer_ptr<Location> pOldLoc = pActor->getLocation();
		if (pOldLoc != this)
		{
			if (pOldLoc)
			{
				std::unique_ptr<Glyph> pPtr = pOldLoc->removeActor(pActor);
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
	std::vector<observer_ptr<Glyph>> all = getAllActors();
	for (observer_ptr<Glyph> pActor : all)
		if (pActor)
			pActor->props.revert();
	for (observer_ptr<Glyph> pActor : all)
		if (pActor)
			pActor->onPlace();
}

inline void Location::render(SDL_Renderer* pRenderer, f32 alpha)
{
	for (observer_ptr<Glyph> pActor : getAllActors())
		if (pActor)
			pActor->render(pRenderer, alpha);
}
