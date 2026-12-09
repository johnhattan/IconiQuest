#pragma once
/*
 * Glyph
 *
 * Base runtime representation for an interactive map object.  Glyph owns or
 * carries transient size, position/property deltas, reveal/toggle behavior,
 * drag state, and glyph rendering information while Location owns lifetime.
 *
 * Virtual onPlace(), onTap(), and onDrop() hooks allow map behavior to be
 * expressed in IconiQuest XML properties and implemented by location-specific logic.
 * Pointer relationships to Location and World are observational, not owning.
 */

#include "pch.hpp"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

class Location;
class World;
struct TTF_Font;

struct Glyph
{
	std::string id;
	std::string name;
	observer_ptr<Location> pLocation;
	observer_ptr<Glyph> pParent;
	std::vector<std::unique_ptr<Glyph>> children;
	PropertyDictionary props;
	f32Rectangle bounds;

	Glyph(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos, const f32Size& rSize);
	Glyph(const std::string& rName, observer_ptr<Location> pLocation, const f32Point& rPos) : Glyph(rName, pLocation, rPos, f32Size(48.0f, 48.0f)) {}
	Glyph(const std::string& rName, observer_ptr<Location> pLocation) : Glyph(rName, pLocation, f32Point(0.0f, 0.0f), f32Size(48.0f, 48.0f)) {}

	virtual ~Glyph() = default;

	std::string getId() const { return id.empty() ? name : id; }
	void setId(const std::string& rId) { id = rId; }
	std::string getName() const { return name; }
	void setName(const std::string& rName) { name = rName; }

	observer_ptr<Location> getLocation() const { return pLocation; }
	void setLocation(observer_ptr<Location> pLoc);

	observer_ptr<Glyph> getParent() const { return pParent; }
	void setParent(observer_ptr<Glyph> pParentActor) { pParent = pParentActor; }
	const std::vector<std::unique_ptr<Glyph>>& getChildren() const { return children; }
	std::vector<std::unique_ptr<Glyph>>& getChildren() { return children; }

	void addChild(std::unique_ptr<Glyph> pChild);
	std::unique_ptr<Glyph> removeChild(observer_ptr<Glyph> pTarget);
	observer_ptr<Glyph> findChild(const std::string& rName) const;
	bool isDescendantOf(observer_ptr<Glyph> pAncestor) const;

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
	virtual bool onDrop(observer_ptr<Glyph> pDroppedActor);

	void render(SDL_Renderer* pRenderer, f32 alpha = 1.0f);

	static bool initCache(SDL_Renderer* pRenderer, const std::string& rImagesDir);
	static void shutdownCache();
	static void setCacheImagesDir(const std::string& rDir);
	static void setCacheGameAssetsRoot(const std::string& rRoot);
	static void setCacheCurrentGame(const std::string& rGame);
	static std::string getCacheImagesDir();
	static observer_ptr<SDL_Texture> getCachedTexture(const std::string& rGlyphName);
	static std::vector<std::string> getAllCacheGlyphs();
	static bool isFromFontAwesome(const std::string& rGlyphName);
	static void renderCachedGlyph(
	    const std::string& rGlyphName,
	    const f32Rectangle& rDst,
	    f32 rotation = 0.0f,
	    bool flipH = false,
	    bool flipV = false,
	    f32 alpha = 1.0f);
	static void renderCachedBlankBackground(const f32Rectangle& rDst, f32 alpha = 1.0f);
	static void clearCache();

private:
	static std::string resolveCachePath(const std::string& rGlyphName);
	static observer_ptr<SDL_Texture> renderCacheFontAwesomeGlyph(const std::string& rGlyphName, i32 size = 48);

	static inline observer_ptr<SDL_Renderer> sCacheRenderer;
	static inline std::string sCacheImagesDir;
	static inline std::string sCacheGameAssetsRoot;
	static inline std::string sCacheCurrentGame = "_default";
	static inline std::unordered_map<std::string, observer_ptr<SDL_Texture>> sCacheTextures;
	static inline observer_ptr<TTF_Font> sCacheFontAwesomeFont;
};
