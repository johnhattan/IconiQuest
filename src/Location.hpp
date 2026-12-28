#pragma once
/*
 * Location
 *
 * Represents one location in a game world.  Location owns its Glyph
 * objects, local property dictionary, bounds, background rendering state,
 * and location-local lifecycle operations.
 *
 * World owns the collection of locations and routes transitions, reversions,
 * and glyph placement through this location abstraction.
 */

#include "Glyph.hpp"
#include "iqfwd.hpp"
#include "pch.hpp"

struct Location
{
	std::string id;
	std::string name;
	observer_ptr<World> pWorld;
	PropertyDictionary props;
	f32Rectangle bounds;
	std::vector<std::unique_ptr<Glyph>> glyphs;

	Location(const std::string& rName, observer_ptr<World> pWorld) :
	    id(rName), name(rName), pWorld(pWorld)
	{
	}
	~Location() = default;
	Location(Location&&) noexcept = default;
	Location& operator=(Location&&) noexcept = default;
	Location(const Location&) = nullfn;
	Location& operator=(const Location&) = nullfn;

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

	const std::vector<std::unique_ptr<Glyph>>& getGlyphs() const { return glyphs; }
	std::vector<std::unique_ptr<Glyph>>& getGlyphs() { return glyphs; }
	std::vector<observer_ptr<Glyph>> getAllGlyphs() const
	{
		std::vector<observer_ptr<Glyph>> all;
		_collectGlyphsPreOrder(glyphs, all);
		return all;
	}

	void addGlyph(std::unique_ptr<Glyph> pGlyph)
	{
		if (pGlyph)
		{
			pGlyph->setParent(nullptr);
			pGlyph->setLocation(this);
			pGlyph->props.set("container", name);
			glyphs.push_back(std::move(pGlyph));
		}
	}

	observer_ptr<Glyph> findGlyph(const std::string& rName) const
	{
		observer_ptr<Glyph> retVal;
		if (!rName.empty())
		{
			std::vector<observer_ptr<Glyph>> all = getAllGlyphs();
			for (usize i = 0; i < all.size() && !retVal; ++i)
			{
				observer_ptr<Glyph> pGlyph = all[i];
				if (pGlyph && (pGlyph->getId() == rName || pGlyph->getName() == rName))
					retVal = pGlyph;
			}

			if (!retVal)
			{
				for (usize i = 0; i < all.size() && !retVal; ++i)
				{
					observer_ptr<Glyph> pGlyph = all[i];
					if (pGlyph)
					{
						const std::string& rGlyphName = pGlyph->getName();
						bool sizeMatch = rGlyphName.size() == rName.size();
						bool caseInsensitiveMatch = sizeMatch && std::equal(rGlyphName.begin(), rGlyphName.end(), rName.begin(), [](char c1, char c2) {
							return std::tolower((unsigned char)c1) == std::tolower((unsigned char)c2);
						});

						if (caseInsensitiveMatch)
							retVal = pGlyph;
					}
				}
			}
		}
		return retVal;
	}

	std::unique_ptr<Glyph> removeGlyph(observer_ptr<Glyph> pTargetGlyph)
	{
		auto it = std::find_if(glyphs.begin(), glyphs.end(), [pTargetGlyph](const std::unique_ptr<Glyph>& pGlyph) { return pGlyph.get() == pTargetGlyph.get(); });

		std::unique_ptr<Glyph> taken;
		if (it != glyphs.end())
		{
			taken = std::move(*it);
			glyphs.erase(it);
			taken->setParent(nullptr);
			taken->setLocation(nullptr);
		}
		else
		{
			for (usize i = 0; i < glyphs.size() && !taken; ++i)
			{
				const auto& pGlyph = glyphs[i];
				if (pGlyph)
				{
					taken = pGlyph->removeChild(pTargetGlyph);
					if (taken)
						taken->setLocation(nullptr);
				}
			}
		}
		return taken;
	}

	void takeGlyph(observer_ptr<Glyph> pGlyph)
	{
		if (pGlyph)
		{
			observer_ptr<Location> pOldLoc = pGlyph->getLocation();
			if (pOldLoc != this)
			{
				if (pOldLoc)
				{
					std::unique_ptr<Glyph> pPtr = pOldLoc->removeGlyph(pGlyph);
					if (pPtr)
						addGlyph(std::move(pPtr));
				}
			}
		}
	}

	bool reparentGlyph(observer_ptr<Glyph> pGlyph, observer_ptr<Glyph> pNewParent)
	{
		bool retVal = false;
		if (pGlyph && pGlyph != pNewParent)
		{
			bool invalidParent = pNewParent && pNewParent->isDescendantOf(pGlyph);
			bool alreadyParented = pGlyph->getParent() == pNewParent;
			if (!invalidParent && !alreadyParented)
			{
				f32Point savedWorldPos = pGlyph->getWorldPos();
				std::unique_ptr<Glyph> owned = removeGlyph(pGlyph);
				if (owned)
				{
					observer_ptr<Glyph> pMoved = owned.get();
					if (pNewParent)
						pNewParent->addChild(std::move(owned));
					else
						addGlyph(std::move(owned));

					pMoved->setWorldPos(savedWorldPos);
					retVal = true;
				}
			}
		}
		return retVal;
	}

	Color getBackgroundColor() const
	{
		std::string rHex = props.get("colorBackground");
		Color retVal = { 15, 15, 20, 255 };
		if (!rHex.empty())
			retVal = Color::fromHex(rHex, { 15, 15, 20, 255 });
		return retVal;
	}

	void revert()
	{
		props.revert();
		std::vector<observer_ptr<Glyph>> all = getAllGlyphs();
		for (observer_ptr<Glyph> pGlyph : all)
			if (pGlyph)
				pGlyph->props.revert();
		for (observer_ptr<Glyph> pGlyph : all)
			if (pGlyph)
				pGlyph->onPlace();
	}

	void render(SDL_Renderer* pRenderer, f32 alpha = 1.0f)
	{
		for (observer_ptr<Glyph> pGlyph : getAllGlyphs())
			if (pGlyph)
				pGlyph->render(pRenderer, alpha);
	}

private:
	void _collectGlyphsPreOrder(const std::vector<std::unique_ptr<Glyph>>& rList, std::vector<observer_ptr<Glyph>>& rOut) const
	{
		for (const auto& pGlyph : rList)
			if (pGlyph)
			{
				rOut.push_back(pGlyph.get());
				_collectGlyphsPreOrder(pGlyph->getChildren(), rOut);
			}
	}
};