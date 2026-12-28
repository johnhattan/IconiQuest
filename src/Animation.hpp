#pragma once
/*
 * Animation
 *
 * Lightweight position animation system built on the Tweeny easing
 * library.  Animation represents one in-flight movement, and
 * AnimationManager owns the collection of active animation records.
 *
 * Animation callbacks are observer-based: Glyph remains owned by Location,
 * and Animation may reference a Glyph only while it has valid external
 * lifetime.
 */

#include "Glyph.hpp"
#include "pch.hpp"

struct Animation
{
	observer_ptr<Glyph> pGlyph;
	f32Point startPos;
	f32Point targetPos;
	tweeny::easing::byNameEasing easing;
	f32 duration;
	f32 elapsed;
	bool isActive;

	Animation() : easing(tweeny::easing::byName("linear")), duration(0), elapsed(0), isActive(false) {}

	void start(observer_ptr<Glyph> pAct, const f32Point& rTarget, f32 dur, const std::string& rEasing = "linear")
	{
		pGlyph = pAct;
		targetPos = rTarget;
		duration = dur;
		elapsed = 0;
		isActive = true;

		easing = tweeny::easing::byName(rEasing);

		if (pGlyph)
			startPos = pGlyph->getPos();
	}

	void update(f32 deltaTime)
	{
		if (!isActive || !pGlyph)
			isActive = false;
		else
		{
			elapsed += deltaTime;
			bool finished = elapsed >= duration;

			f32 progress = finished ? 1.0f : elapsed / duration;
			f32 easedProgress = easing(progress, 0.0f, 1.0f);

			f32 x = startPos.x + (targetPos.x - startPos.x) * easedProgress;
			f32 y = startPos.y + (targetPos.y - startPos.y) * easedProgress;
			pGlyph->setPos({ x, y });

			if (finished)
				isActive = false;
		}
	}

	bool isRunning() const { return isActive; }
};

struct AnimationManager
{
	static AnimationManager& instance()
	{
		static AnimationManager inst;
		return inst;
	}

	void update(f32 deltaTime)
	{
		for (auto& anim : _animations)
			if (anim.isActive)
				anim.update(deltaTime);

		auto retVal = std::remove_if(_animations.begin(), _animations.end(),
		    [](const Animation& anim) { return !anim.isActive; });
		_animations.erase(retVal, _animations.end());
	}

	void animate(observer_ptr<Glyph> pGlyph, const f32Point& rTarget, f32 duration, const std::string& rEasing = "linear")
	{
		if (pGlyph)
		{
			auto retVal = std::remove_if(_animations.begin(), _animations.end(),
			    [pGlyph](const Animation& rAnimation) { return rAnimation.pGlyph == pGlyph; });
			_animations.erase(retVal, _animations.end());

			Animation anim;
			anim.start(pGlyph, rTarget, duration, rEasing);
			_animations.push_back(anim);
		}
	}

	void clear()
	{
		_animations.clear();
	}

private:
	AnimationManager() = default;
	~AnimationManager() = default;

	std::vector<Animation> _animations;
};
