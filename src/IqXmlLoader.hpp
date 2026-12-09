#pragma once
/*
 * IqXmlLoader
 *
 * IconiQuest XML import/export interface for game data. IqXmlLoader reads
 * <game>/<world>/<location> hierarchies (with nested entities) into World,
 * Location, Glyph, bounds, and property structures.
 */

#include "World.hpp"
#include "pch.hpp"

struct IqXmlLoader
{
	static bool loadWorld(World& rWorld, const std::string& rXmlPath);
	static bool saveWorld(const World& rWorld, const std::string& rXmlPath);
	static bool saveWorldToString(const World& rWorld, std::string& rOutXml);
};
