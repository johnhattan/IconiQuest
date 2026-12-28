#pragma once
/*
 * Pod
 *
 * Defines a corner-anchored, animated UI pod that inherits from Location.
 * Pod owns its presentation state, collapse/expand animation, and its child
 * Glyph objects (via Location::glyphs).
 *
 * getPodRect() and onClick() share the logical viewport coordinate system.
 * Rendering applies the caller-provided DPI scale to convert logical geometry
 * into physical renderer pixels.
 */

#include "Glyph.hpp"
#include "Location.hpp"
#include "iqfwd.hpp"
#include "pch.hpp"

enum struct PodCorner
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight
};

struct Pod : public Location
{
	~Pod();
	Pod(Pod&& other) noexcept
	    : Location(std::move(other)),
	      corner(other.corner),
	      expandedWidth(other.expandedWidth),
	      expandedHeight(other.expandedHeight),
	      glyphName(std::move(other.glyphName)),
	      easingName(std::move(other.easingName)),
	      onDrop(std::move(other.onDrop)),
	      definedInMap(other.definedInMap),
	      isExpanded(other.isExpanded),
	      animationProgress(other.animationProgress),
	      iconSize(other.iconSize),
	      animationDuration(other.animationDuration),
	      cornerPadding(other.cornerPadding),
	      easing(std::move(other.easing))
	{
		for (auto& pSlot : glyphs)
		{
			if (pSlot)
				pSlot->pLocation = this;
		}
	}
	Pod& operator=(Pod&&) noexcept = default;
	Pod(const Pod&) = nullfn;
	Pod& operator=(const Pod&) = nullfn;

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
	    Location("", nullptr),
	    corner(c),
	    expandedWidth(w),
	    expandedHeight(h),
	    glyphName(rGlyph),
	    easingName(rEasing),
	    easing(tweeny::easing::byName(rEasing))
	{
		name = rGlyph;
	}

	void update(f32 dt)
	{
		f32 targetProgress = isExpanded ? 1.0f : 0.0f;
		if (animationProgress != targetProgress)
		{
			f32 direction = targetProgress > animationProgress ? 1.0f : -1.0f;
			f32 changeRate = dt / animationDuration;
			f32 newProgress = animationProgress + direction * changeRate;
			animationProgress = std::clamp(newProgress, 0.0f, 1.0f);

			if (animationProgress == targetProgress)
				animationProgress = targetProgress;
		}
	}

	void render(SDL_Renderer* pRenderer, f32 viewportWidth, f32 viewportHeight, f32 dpiScale = 1.0f)
	{
		bool canRender = pRenderer;
		if (canRender)
		{
			f32Rectangle podRect = getPodRect(viewportWidth, viewportHeight);

			// Draw pod background: light fill with dark outline
			i16 x1 = (i16)(podRect.x * dpiScale);
			i16 y1 = (i16)(podRect.y * dpiScale);
			i16 x2 = (i16)((podRect.x + podRect.w) * dpiScale);
			i16 y2 = (i16)((podRect.y + podRect.h) * dpiScale);
			i16 radius = (i16)(12 * dpiScale);

			// Light background fill
			roundedBoxRGBA(pRenderer, x1, y1, x2, y2, radius, 220, 220, 225, 255);

			// Dark outline
			roundedRectangleRGBA(pRenderer, x1, y1, x2, y2, radius, 50, 50, 60, 255);

			// Draw icon at the pod's on-screen corner (icon position is relative to the pod)
			// For BottomLeft: icon is at top-right corner of pod (the part sticking out)
			// For TopRight: icon is at bottom-left corner of pod (the part sticking out)
			f32Point iconPosInPod = f32Point(0, 0);
			if (corner == PodCorner::TopLeft)
				iconPosInPod = f32Point(expandedWidth - iconSize, expandedHeight - iconSize); // Bottom-right
			else if (corner == PodCorner::TopRight)
				iconPosInPod = f32Point(0, expandedHeight - iconSize); // Bottom-left
			else if (corner == PodCorner::BottomLeft)
				iconPosInPod = f32Point(expandedWidth - iconSize, 0); // Top-right
			else
				iconPosInPod = f32Point(0, 0); // Top-left

			f32Point iconScreenPos((podRect.x + iconPosInPod.x) * dpiScale, (podRect.y + iconPosInPod.y) * dpiScale);
			f32Rectangle iconRect(iconScreenPos.x, iconScreenPos.y, iconSize * dpiScale, iconSize * dpiScale);
			Glyph::renderCachedGlyph(glyphName, iconRect);

			// Render pod glyphs while pod is visible (animationProgress > 0), not just when expanded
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

		f32Point iconPosInPod = f32Point(0, 0);
		if (corner == PodCorner::TopLeft)
			iconPosInPod = f32Point(expandedWidth - iconSize, expandedHeight - iconSize);
		else if (corner == PodCorner::TopRight)
			iconPosInPod = f32Point(0, expandedHeight - iconSize);
		else if (corner == PodCorner::BottomLeft)
			iconPosInPod = f32Point(expandedWidth - iconSize, 0);
		else
			iconPosInPod = f32Point(0, 0);

		f32Point iconScreenPos(podRect.x + iconPosInPod.x, podRect.y + iconPosInPod.y);
		f32Rectangle iconRect(iconScreenPos.x, iconScreenPos.y, iconSize, iconSize);

		bool clickedOnIcon = rScreenPt.x >= iconRect.x && rScreenPt.x < iconRect.x + iconRect.w && rScreenPt.y >= iconRect.y && rScreenPt.y < iconRect.y + iconRect.h;

		if (clickedOnIcon)
		{
			isExpanded = !isExpanded;
			retVal = true;
		}
		else
		{
			bool wasExpanded = isExpanded;
			if (isExpanded)
			{
				bool clickedInPod = rScreenPt.x >= podRect.x && rScreenPt.x < podRect.x + podRect.w && rScreenPt.y >= podRect.y && rScreenPt.y < podRect.y + podRect.h;
				if (!clickedInPod)
				{
					isExpanded = false;
					retVal = true;
				}
				else
					retVal = wasExpanded;
			}
			else
				retVal = wasExpanded;
		}

		return retVal;
	}

	f32Rectangle getPodRect(f32 viewportWidth, f32 viewportHeight) const
	{
		f32 easedProgress = easing(animationProgress, 0.0f, 1.0f);
		f32 x = 0.0f;
		f32 y = 0.0f;

		// Calculate icon position within pod based on corner
		f32 iconPosX = 0.0f;
		f32 iconPosY = 0.0f;

		if (corner == PodCorner::TopLeft)
		{
			iconPosX = expandedWidth - iconSize;
			iconPosY = expandedHeight - iconSize;
		}
		else if (corner == PodCorner::TopRight)
		{
			iconPosX = 0.0f;
			iconPosY = expandedHeight - iconSize;
		}
		else if (corner == PodCorner::BottomLeft)
		{
			iconPosX = expandedWidth - iconSize;
			iconPosY = 0.0f;
		}
		else
		{
			iconPosX = 0.0f;
			iconPosY = 0.0f;
		}

		// Calculate collapsed and expanded pod positions based on corner
		if (corner == PodCorner::TopLeft)
		{
			// Icon peeks from top-left
			f32 collapsedX = cornerPadding - iconPosX;
			f32 collapsedY = cornerPadding - iconPosY;
			f32 expandedX = 0.0f;
			f32 expandedY = 0.0f;
			x = collapsedX + (expandedX - collapsedX) * easedProgress;
			y = collapsedY + (expandedY - collapsedY) * easedProgress;
		}
		else if (corner == PodCorner::TopRight)
		{ // Icon peeks from top-right
			f32 collapsedX = viewportWidth - cornerPadding - iconSize - iconPosX;
			f32 collapsedY = cornerPadding - iconPosY;
			f32 expandedX = viewportWidth - expandedWidth;
			f32 expandedY = 0.0f;
			x = collapsedX + (expandedX - collapsedX) * easedProgress;
			y = collapsedY + (expandedY - collapsedY) * easedProgress;
		}
		else if (corner == PodCorner::BottomLeft)
		{ // Icon peeks from bottom-left
			f32 collapsedX = cornerPadding - iconPosX;
			f32 collapsedY = viewportHeight - cornerPadding - iconSize - iconPosY;
			f32 expandedX = 0.0f;
			f32 expandedY = viewportHeight - expandedHeight;
			x = collapsedX + (expandedX - collapsedX) * easedProgress;
			y = collapsedY + (expandedY - collapsedY) * easedProgress;
		}
		else
		{ // Icon peeks from bottom-right
			f32 collapsedX = viewportWidth - cornerPadding - iconSize - iconPosX;
			f32 collapsedY = viewportHeight - cornerPadding - iconSize - iconPosY;
			f32 expandedX = viewportWidth - expandedWidth;
			f32 expandedY = viewportHeight - expandedHeight;
			x = collapsedX + (expandedX - collapsedX) * easedProgress;
			y = collapsedY + (expandedY - collapsedY) * easedProgress;
		}

		return f32Rectangle(x, y, expandedWidth, expandedHeight);
	}

	bool isDragTarget() const
	{
		return props.getBool("dragtarget", props.getBool("dragTarget", false));
	}

private:
	f32Point getCornerPosition(f32 viewportWidth, f32 viewportHeight) const
	{
		f32 x = 0.0f;
		f32 y = 0.0f;

		if (corner == PodCorner::TopLeft)
		{
			x = cornerPadding;
			y = cornerPadding;
		}
		else if (corner == PodCorner::TopRight)
		{
			x = viewportWidth - iconSize - cornerPadding;
			y = cornerPadding;
		}
		else if (corner == PodCorner::BottomLeft)
		{
			x = cornerPadding;
			y = viewportHeight - iconSize - cornerPadding;
		}
		else
		{
			x = viewportWidth - iconSize - cornerPadding;
			y = viewportHeight - iconSize - cornerPadding;
		}

		return f32Point(x, y);
	}
};
