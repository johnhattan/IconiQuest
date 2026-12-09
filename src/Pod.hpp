#pragma once
/*
 * Pod
 *
 * Defines a corner-anchored, animated UI pod used for the settings and
 * inventory interfaces.  Pod owns only presentation state and the animation
 * between collapsed and expanded positions; it observes inventory item data
 * owned by World and never owns those Glyph objects.
 *
 * getPodRect() and onClick() share the logical viewport coordinate system.
 * Rendering applies the caller-provided DPI scale to convert logical geometry
 * into physical renderer pixels.
 */

#include "Glyph.hpp"
#include "SDL3_gfxPrimitives.h"
#include "pch.hpp"
#include <tweeny/tweeny.h>

#include <tweeny/detail/easing/by-name.h>

enum class PodCorner
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight
};

class Glyph;

struct Pod
{
	struct Slot
	{
		std::string name;
		std::string glyphName;
		f32Rectangle bounds;
		PropertyDictionary props;
	};

	std::string name;
	PodCorner corner;
	f32 expandedWidth;
	f32 expandedHeight;
	std::string glyphName;
	std::string easingName = "linear";
	PropertyDictionary props;
	std::vector<Slot> slots;
	bool definedInMap = false;

	bool isExpanded = false;
	f32 animationProgress = 0.0f;
	f32 iconSize = 48.0f;
	f32 animationDuration = 0.5f;
	f32 cornerPadding = 8.0f;
	tweeny::easing::byNameEasing easing;

	// For inventory pod
	observer_ptr<std::vector<observer_ptr<Glyph>>> pInventoryItems = nullptr;
	i32 inventoryCols = 0;
	i32 inventoryRows = 0;

	Pod(PodCorner c, f32 w, f32 h, const std::string& rGlyph, const std::string& rEasing = "linear");

	void update(f32 dt);
	void render(SDL_Renderer* pRenderer, f32 viewportWidth, f32 viewportHeight, f32 dpiScale = 1.0f);
	bool onClick(const f32Point& rScreenPt, f32 viewportWidth, f32 viewportHeight);
	f32Rectangle getPodRect(f32 viewportWidth, f32 viewportHeight) const;
	i32 getInventorySlotCount() const;
	bool isDragTarget() const
	{
		return props.getBool("dragtarget", props.getBool("dragTarget", false));
	}

	static f32 calculateInventoryWidth(i32 cols);
	static f32 calculateInventoryHeight(i32 rows);

private:
	f32Point getCornerPosition(f32 viewportWidth, f32 viewportHeight) const;
};

inline Pod::Pod(PodCorner c, f32 w, f32 h, const std::string& rGlyph, const std::string& rEasing) : corner(c), expandedWidth(w), expandedHeight(h), glyphName(rGlyph), easingName(rEasing), easing(tweeny::easing::byName(rEasing))
{
	name = rGlyph;
}

inline f32 Pod::calculateInventoryWidth(i32 cols)
{
	f32 slotSize = 44.0f;
	f32 gap = 12.0f;
	f32 padding = 16.0f;
	f32 iconSize = 48.0f;
	// Icon takes up space on left, then gap, then inventory grid
	return iconSize + gap + padding + (cols * slotSize) + ((cols - 1) * gap) + padding;
}

inline f32 Pod::calculateInventoryHeight(i32 rows)
{
	f32 slotSize = 44.0f;
	f32 gap = 12.0f;
	f32 padding = 16.0f;
	return padding + (rows * slotSize) + ((rows - 1) * gap) + padding;
}

inline void Pod::update(f32 dt)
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

inline void Pod::render(SDL_Renderer* pRenderer, f32 viewportWidth, f32 viewportHeight, f32 dpiScale)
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

		// Render inventory items while pod is visible (animationProgress > 0), not just when expanded
		if (animationProgress > 0.01f)
		{
			if (!slots.empty())
			{
				for (const Slot& rSlot : slots)
				{
					std::string slotGlyph = rSlot.glyphName.empty() ? "_podInventoryBlank" : rSlot.glyphName;
					f32Rectangle slotRect((podRect.x + rSlot.bounds.x) * dpiScale, (podRect.y + rSlot.bounds.y) * dpiScale, rSlot.bounds.w * dpiScale, rSlot.bounds.h * dpiScale);
					Glyph::renderCachedGlyph(slotGlyph, slotRect, 0.0f, false, false, animationProgress * 0.7f);
				}
				if (pInventoryItems)
				{
					for (uindex i = 0; (i < pInventoryItems->size()) && i < slots.size(); ++i)
					{
						if ((*pInventoryItems)[i])
						{
							const Slot& rSlot = slots[i];
							f32Rectangle itemRect((podRect.x + rSlot.bounds.x) * dpiScale, (podRect.y + rSlot.bounds.y) * dpiScale, rSlot.bounds.w * dpiScale, rSlot.bounds.h * dpiScale);
							auto pActor = (*pInventoryItems)[i];
							if (pActor && !pActor->isHidden())
							{
								if (pActor->isDrawBackground())
									Glyph::renderCachedBlankBackground(itemRect, animationProgress);
								Glyph::renderCachedGlyph(pActor->getActiveGlyph(), itemRect, pActor->getRotation(), pActor->isFlipHoriz(), pActor->isFlipVert(), animationProgress);
							}
						}
					}
				}
			}
			else if (pInventoryItems && inventoryCols > 0 && inventoryRows > 0)
			{
				f32 slotSize = 44.0f;
				f32 gap = 12.0f;
				f32 padding = 16.0f;

				// Calculate starting position based on corner
				f32 startX = podRect.x + padding;
				f32 startY = podRect.y + padding;

				// For corners where icon is on the left, start inventory after the icon
				if (corner == PodCorner::TopRight || corner == PodCorner::BottomRight)
					startX = podRect.x + iconSize + gap;

				for (i32 r = 0; r < inventoryRows; ++r)
				{
					for (i32 c = 0; c < inventoryCols; ++c)
					{
						f32 sx = (startX + c * (slotSize + gap)) * dpiScale;
						f32 sy = (startY + r * (slotSize + gap)) * dpiScale;
						f32Rectangle slotRect(sx, sy, slotSize * dpiScale, slotSize * dpiScale);
						Glyph::renderCachedGlyph("_podInventoryBlank", slotRect, 0.0f, false, false, animationProgress * 0.7f);
					}
				}

				for (uindex i = 0; (i < pInventoryItems->size()) && (i32)(i / inventoryCols) < inventoryRows; ++i)
				{
					if ((*pInventoryItems)[i])
					{
						i32 r = (i32)(i / inventoryCols);
						i32 c = (i32)(i % inventoryCols);
						f32 sx = (startX + c * (slotSize + gap)) * dpiScale;
						f32 sy = (startY + r * (slotSize + gap)) * dpiScale;
						f32Rectangle itemRect(sx, sy, slotSize * dpiScale, slotSize * dpiScale);
						auto pActor = (*pInventoryItems)[i];
						if (pActor && !pActor->isHidden())
						{
							if (pActor->isDrawBackground())
								Glyph::renderCachedBlankBackground(itemRect, animationProgress);
							Glyph::renderCachedGlyph(pActor->getActiveGlyph(), itemRect, pActor->getRotation(), pActor->isFlipHoriz(), pActor->isFlipVert(), animationProgress);
						}
					}
				}
			}
		}
	}
}

inline i32 Pod::getInventorySlotCount() const
{
	i32 retVal = inventoryCols * inventoryRows;
	if (!slots.empty())
		retVal = (i32)slots.size();
	return retVal;
}

inline bool Pod::onClick(const f32Point& rScreenPt, f32 viewportWidth, f32 viewportHeight)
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
			{
				retVal = wasExpanded;
			}
		}
		else
		{
			retVal = wasExpanded;
		}
	}

	return retVal;
}

inline f32Rectangle Pod::getPodRect(f32 viewportWidth, f32 viewportHeight) const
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
	{
		// Icon peeks from top-right
		f32 collapsedX = viewportWidth - cornerPadding - iconSize - iconPosX;
		f32 collapsedY = cornerPadding - iconPosY;
		f32 expandedX = viewportWidth - expandedWidth;
		f32 expandedY = 0.0f;
		x = collapsedX + (expandedX - collapsedX) * easedProgress;
		y = collapsedY + (expandedY - collapsedY) * easedProgress;
	}
	else if (corner == PodCorner::BottomLeft)
	{
		// Icon peeks from bottom-left
		f32 collapsedX = cornerPadding - iconPosX;
		f32 collapsedY = viewportHeight - cornerPadding - iconSize - iconPosY;
		f32 expandedX = 0.0f;
		f32 expandedY = viewportHeight - expandedHeight;
		x = collapsedX + (expandedX - collapsedX) * easedProgress;
		y = collapsedY + (expandedY - collapsedY) * easedProgress;
	}
	else
	{
		// Icon peeks from bottom-right
		f32 collapsedX = viewportWidth - cornerPadding - iconSize - iconPosX;
		f32 collapsedY = viewportHeight - cornerPadding - iconSize - iconPosY;
		f32 expandedX = viewportWidth - expandedWidth;
		f32 expandedY = viewportHeight - expandedHeight;
		x = collapsedX + (expandedX - collapsedX) * easedProgress;
		y = collapsedY + (expandedY - collapsedY) * easedProgress;
	}

	return f32Rectangle(x, y, expandedWidth, expandedHeight);
}

inline f32Point Pod::getCornerPosition(f32 viewportWidth, f32 viewportHeight) const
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
