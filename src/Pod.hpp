#pragma once
/*
 * Pod
 *
 * Defines a corner-anchored, animated UI pod that inherits from GlyphContainer.
 * Pod owns its presentation state, collapse/expand animation, and its child
 * Glyph objects (via GlyphContainer::glyphs).
 *
 * getPodRect() and onClick() share the logical viewport coordinate system.
 * Rendering applies the caller-provided DPI scale to convert logical geometry
 * into physical renderer pixels.
 */

#include "pch.hpp"

#include "Glyph.hpp"
#include "iqfwd.hpp"

enum struct PodCorner
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight
};

inline std::pair<const char*, const char*> podCornerToAnchors(PodCorner corner)
{
	std::pair<const char*, const char*> retVal = { "left", "top" };
	switch (corner)
	{
		case PodCorner::TopLeft:
			retVal = { "left", "top" };
			endcase;
		case PodCorner::TopRight:
			retVal = { "right", "top" };
			endcase;
		case PodCorner::BottomLeft:
			retVal = { "left", "bottom" };
			endcase;
		case PodCorner::BottomRight:
			retVal = { "right", "bottom" };
			endcase;
	}
	return retVal;
}

inline PodCorner podCornerFromAnchors(PodCorner fallback, std::string_view xAnchor, std::string_view yAnchor)
{
	PodCorner retVal = fallback;
	bool xLeft = equalsIgnoreCase(xAnchor, "left");
	bool xRight = equalsIgnoreCase(xAnchor, "right");
	bool yTop = equalsIgnoreCase(yAnchor, "top");
	bool yBottom = equalsIgnoreCase(yAnchor, "bottom");

	if (xLeft || xRight || yTop || yBottom)
	{
		bool useLeft = xLeft || (!xRight && (fallback == PodCorner::TopLeft || fallback == PodCorner::BottomLeft));
		bool useTop = yTop || (!yBottom && (fallback == PodCorner::TopLeft || fallback == PodCorner::TopRight));

		if (useLeft && useTop)
			retVal = PodCorner::TopLeft;
		else if (!useLeft && useTop)
			retVal = PodCorner::TopRight;
		else if (useLeft && !useTop)
			retVal = PodCorner::BottomLeft;
		else
			retVal = PodCorner::BottomRight;
	}
	return retVal;
}

struct Pod : public GlyphContainer
{
	~Pod() override = default;

	PodCorner corner;
	f32 expandedWidth;
	f32 expandedHeight;
	std::string glyphName;
	std::string easingName = "linear";
	std::string onDrop;
	bool definedInMap = false;

	bool isExpanded = false;
	f32 animationProgress = 0.0f;
	f32 iconSize = 48.0f;
	f32 animationDuration = 0.5f;
	f32 cornerPadding = 8.0f;
	tweeny::easing::byNameEasing easing;

	Pod(PodCorner c, f32 w, f32 h, const std::string& rGlyph, const std::string& rEasing = "linear") :
	    GlyphContainer(rGlyph, nullptr),
	    corner(c),
	    expandedWidth(w),
	    expandedHeight(h),
	    glyphName(rGlyph),
	    easingName(rEasing),
	    easing(resolveEasing(rEasing, "linear"))
	{
	}

	f32Point getIconPosInPod() const
	{
		f32Point retVal(0.0f, 0.0f);
		if (corner == PodCorner::TopLeft)
			retVal = f32Point(expandedWidth - iconSize, expandedHeight - iconSize);
		else if (corner == PodCorner::TopRight)
			retVal = f32Point(0.0f, expandedHeight - iconSize);
		else if (corner == PodCorner::BottomLeft)
			retVal = f32Point(expandedWidth - iconSize, 0.0f);
		return retVal;
	}

	void update(f32 dt)
	{
		f32 targetProgress = isExpanded ? 1.0f : 0.0f;
		if (animationProgress != targetProgress)
		{
			f32 direction = targetProgress > animationProgress ? 1.0f : -1.0f;
			f32 changeRate = dt / animationDuration;
			animationProgress = std::clamp(animationProgress + direction * changeRate, 0.0f, 1.0f);
		}
	}

	void render(SDL_Renderer* pRenderer, f32 viewportWidth, f32 viewportHeight, f32 dpiScale = 1.0f)
	{
		if (pRenderer)
		{
			f32Rectangle podRect = getPodRect(viewportWidth, viewportHeight);
			GlyphCache::instance().renderNineSlice("_podPanel", podRect.scaled(dpiScale), 16.0f, dpiScale);

			f32Point iconPosInPod = getIconPosInPod();
			f32Rectangle iconRect((podRect.x + iconPosInPod.x) * dpiScale, (podRect.y + iconPosInPod.y) * dpiScale, iconSize * dpiScale, iconSize * dpiScale);
			GlyphCache::instance().renderGlyph(glyphName, iconRect);

			if ((animationProgress > 0.01f) && (!glyphs.empty()))
			{
				for (const auto& pSlot : glyphs)
					if (pSlot)
						pSlot->render(pRenderer, f32Point(podRect.x, podRect.y), dpiScale, animationProgress);
			}
		}
	}

	bool onClick(const f32Point& rScreenPt, f32 viewportWidth, f32 viewportHeight)
	{
		f32Rectangle podRect = getPodRect(viewportWidth, viewportHeight);
		bool retVal = false;

		f32Point iconPosInPod = getIconPosInPod();
		f32Rectangle iconRect(podRect.x + iconPosInPod.x, podRect.y + iconPosInPod.y, iconSize, iconSize);

		bool clickedOnIcon = rScreenPt.x >= iconRect.x && rScreenPt.x < iconRect.x + iconRect.w && rScreenPt.y >= iconRect.y && rScreenPt.y < iconRect.y + iconRect.h;

		if (clickedOnIcon)
		{
			isExpanded = !isExpanded;
			retVal = true;
		}
		else if (isExpanded)
		{
			bool clickedInPod = rScreenPt.x >= podRect.x && rScreenPt.x < podRect.x + podRect.w && rScreenPt.y >= podRect.y && rScreenPt.y < podRect.y + podRect.h;
			if (!clickedInPod)
				isExpanded = false;
			retVal = true;
		}

		return retVal;
	}

	f32Rectangle getPodRect(f32 viewportWidth, f32 viewportHeight) const
	{
		f32 easedProgress = easing(animationProgress, 0.0f, 1.0f);
		f32Point iconPos = getIconPosInPod();

		bool isRight = (corner == PodCorner::TopRight || corner == PodCorner::BottomRight);
		bool isBottom = (corner == PodCorner::BottomLeft || corner == PodCorner::BottomRight);

		f32 collapsedX = isRight ? (viewportWidth - cornerPadding - iconSize - iconPos.x) : (cornerPadding - iconPos.x);
		f32 collapsedY = isBottom ? (viewportHeight - cornerPadding - iconSize - iconPos.y) : (cornerPadding - iconPos.y);
		f32 expandedX = isRight ? (viewportWidth - expandedWidth) : 0.0f;
		f32 expandedY = isBottom ? (viewportHeight - expandedHeight) : 0.0f;

		f32 x = collapsedX + (expandedX - collapsedX) * easedProgress;
		f32 y = collapsedY + (expandedY - collapsedY) * easedProgress;

		return f32Rectangle(x, y, expandedWidth, expandedHeight);
	}

	bool isDragTarget() const
	{
		return props.getBool("dragtarget", props.getBool("dragTarget", false));
	}
};
