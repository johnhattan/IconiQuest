#pragma once
/*
 * Location
 *
 * Represents one world-space location in a game world. Inherits glyph
 * ownership, lookup, and container operations from GlyphContainer, and adds
 * world-space bounds and background rendering state.
 */

#include "pch.hpp"

#include "Glyph.hpp"
#include "iqfwd.hpp"

struct Location : public GlyphContainer
{
	Location(const std::string& rName, observer_ptr<World> pWorld) :
	    GlyphContainer(rName, pWorld)
	{
	}
	~Location() override = default;

	f32Rectangle getBounds() const
	{
		_refreshBoundsCache();
		return _cachedBounds;
	}

	void setBounds(const f32Rectangle& rBounds)
	{
		props.setFloat("x", rBounds.x);
		props.setFloat("y", rBounds.y);
		props.setFloat("width", rBounds.w);
		props.setFloat("height", rBounds.h);
	}

	void setOrgBounds(const f32Rectangle& rBounds)
	{
		props.setOrg("x", fmt::format("{}", rBounds.x));
		props.setOrg("y", fmt::format("{}", rBounds.y));
		props.setOrg("width", fmt::format("{}", rBounds.w));
		props.setOrg("height", fmt::format("{}", rBounds.h));
	}

	f32Point getOrigin() const override
	{
		_refreshBoundsCache();
		return { _cachedBounds.x, _cachedBounds.y };
	}

	Color getBackgroundColor() const
	{
		std::string rHex = props.get("colorBackground");
		Color retVal = { 15, 15, 20, 255 };
		if (!rHex.empty())
			retVal = Color::fromHex(rHex, { 15, 15, 20, 255 });
		return retVal;
	}

private:
	void _refreshBoundsCache() const
	{
		u64 rev = props.getRevision();
		if (_cachedBoundsRev != rev)
		{
			_cachedBounds.x = props.getFloat("x", 0.0f);
			_cachedBounds.y = props.getFloat("y", 0.0f);
			_cachedBounds.w = props.getFloat("width", 0.0f);
			_cachedBounds.h = props.getFloat("height", 0.0f);
			_cachedBoundsRev = rev;
		}
	}

	mutable f32Rectangle _cachedBounds;
	mutable u64 _cachedBoundsRev = 0;
};
