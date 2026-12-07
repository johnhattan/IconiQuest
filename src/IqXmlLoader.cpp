#include "IqXmlLoader.hpp"
#include "pch.hpp"
#include <pugixml.hpp>

namespace
{
	std::string trim(std::string value)
	{
		std::string retVal;
		auto itStart = std::find_if_not(value.begin(), value.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
		auto itEnd = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
		if (itStart < itEnd)
			retVal = std::string(itStart, itEnd);
		return retVal;
	}

	std::vector<std::string> splitActions(const std::string& rHandler)
	{
		std::vector<std::string> retVal;
		std::stringstream ss(rHandler);
		std::string segment;
		while (std::getline(ss, segment, ';'))
		{
			segment = trim(segment);
			if (!segment.empty())
				retVal.push_back(segment);
		}
		return retVal;
	}

	std::string stripGlyphExtension(const std::string& rGlyph)
	{
		std::string retVal = rGlyph;
		std::filesystem::path glyphPath(rGlyph);
		if (glyphPath.has_extension())
		{
			std::string ext = glyphPath.extension().string();
			if (ext == ".svg" || ext == ".png")
				retVal = glyphPath.stem().string();
		}
		return retVal;
	}

	void parseTapHandler(const std::string& rHandler, PropertyDictionary& rProps)
	{
		std::vector<std::string> revealTargets;
		std::vector<std::string> syncTargets;

		const auto& actions = splitActions(rHandler);
		for (const auto& rAction : actions)
		{
			std::stringstream actionStream(rAction);
			std::string command;
			actionStream >> command;

			if (command == "reveal")
			{
				std::string target;
				actionStream >> target;
				if (!target.empty())
					revealTargets.push_back(target);
			}
			else if (command == "go")
			{
				std::string destination;
				actionStream >> destination;
				if (!destination.empty())
					rProps.setOrg("relocaterDest", destination);
			}
			else if (command == "toggle")
			{
				rProps.setOrg("toggle", "true");
			}
			else if (command == "load")
			{
				std::string target;
				actionStream >> target;
				if (!target.empty())
					rProps.setOrg("loadWorld", target);
			}
			else if (command == "reveal_sync")
			{
				std::string target;
				actionStream >> target;
				if (!target.empty())
					syncTargets.push_back(target);
			}
		}

		if (!revealTargets.empty())
		{
			std::string value;
			for (uindex i = 0; i < revealTargets.size(); ++i)
			{
				if (i != 0)
					value += ",";
				value += revealTargets[i];
			}
			rProps.setOrg("revealActor", value);
		}

		if (!syncTargets.empty())
		{
			std::string value;
			for (uindex i = 0; i < syncTargets.size(); ++i)
			{
				if (i != 0)
					value += ",";
				value += syncTargets[i];
			}
			rProps.setOrg("revealActorSync", value);
		}
	}

	void parseDropHandler(const std::string& rHandler, PropertyDictionary& rProps)
	{
		const auto& actions = splitActions(rHandler);
		for (const auto& rAction : actions)
		{
			std::stringstream actionStream(rAction);
			std::string command;
			actionStream >> command;

			if (command == "place")
			{
				std::string triggerItem;
				std::string onKeyword;
				std::string target;
				actionStream >> triggerItem >> onKeyword >> target;
				if (!triggerItem.empty() && (onKeyword == "on" || onKeyword == "and"))
				{
					rProps.setOrg("toggleTrigger", triggerItem);
					rProps.setOrg("toggleTriggerKeep", "true");
				}
			}
			else if (command == "toggle")
			{
				rProps.setOrg("toggle", "true");
			}
			else if (command == "load")
			{
				std::string target;
				actionStream >> target;
				if (!target.empty())
					rProps.setOrg("loadWorld", target);
			}
		}
	}

	void copyNodeAttributes(pugi::xml_node node, PropertyDictionary& rProps, const std::set<std::string>& rReserved)
	{
		for (const auto& attr : node.attributes())
		{
			std::string key = attr.name();
			if (rReserved.find(key) == rReserved.end())
				rProps.setOrg(key, attr.value());
		}
	}

	void parseEntityRecursive(
	    pugi::xml_node node,
	    observer_ptr<Location> pLocation,
	    observer_ptr<Actor> pParent,
	    const std::string& rContainerName)
	{
		const std::string nodeType = node.name();
		bool isEntityType = nodeType == "item" || nodeType == "glyph" || nodeType == "entity";
		std::string name = node.attribute("name").as_string();
		if (isEntityType && pLocation && !name.empty())
		{

		f32 relX = node.attribute("x").as_float(0.0f);
		f32 relY = node.attribute("y").as_float(0.0f);
		f32 width = node.attribute("w").as_float(node.attribute("width").as_float(48.0f));
		f32 height = node.attribute("h").as_float(node.attribute("height").as_float(48.0f));

		auto pActor = std::make_unique<Actor>(name, pLocation, f32Point(relX, relY), f32Size(width, height));
		pActor->props.setOrg("container", rContainerName);
		pActor->props.setOrg("location", pLocation->getName());
		pActor->props.setOrg("nodeType", nodeType);

		if (nodeType == "item")
		{
			pActor->props.setOrg("item", "true");
			pActor->props.setOrg("draggable", "true");
		}

		if (node.attribute("visible"))
			pActor->setHidden(!node.attribute("visible").as_bool(true));
		else if (node.attribute("hidden"))
			pActor->setHidden(node.attribute("hidden").as_bool(false));

		if (node.attribute("glyph"))
			pActor->props.setOrg("glyph", stripGlyphExtension(node.attribute("glyph").as_string()));

		copyNodeAttributes(node, pActor->props, { "name", "x", "y", "w", "h", "width", "height", "hidden", "visible", "glyph", "onTap", "onDrop" });

		if (node.attribute("onTap"))
			parseTapHandler(node.attribute("onTap").as_string(), pActor->props);
		if (node.attribute("onDrop"))
			parseDropHandler(node.attribute("onDrop").as_string(), pActor->props);

		observer_ptr<Actor> pActorRaw = pActor.get();
		if (pParent)
			pParent->addChild(std::move(pActor));
		else
			pLocation->addActor(std::move(pActor));

		for (auto child : node.children())
			parseEntityRecursive(child, pLocation, pActorRaw, name);
		}
	}

	f32Rectangle deriveBoundsFromActors(const Location& rLocation, const f32Point& rLocationOrigin)
	{
		bool hasActor = false;
		f32Rectangle bounds;
		for (observer_ptr<Actor> pActor : rLocation.getAllActors())
		{
			if (pActor)
			{
				f32Rectangle actorBounds = pActor->getBounds();
				if (!hasActor)
				{
					bounds = actorBounds;
					hasActor = true;
				}
				else
					bounds = bounds.Union(actorBounds);
			}
		}

		if (!hasActor)
			bounds = f32Rectangle(rLocationOrigin.x - 400.0f, rLocationOrigin.y - 300.0f, 800.0f, 600.0f);
		else
		{
			f32 padding = 120.0f;
			bounds.x -= padding;
			bounds.y -= padding;
			bounds.w += padding * 2.0f;
			bounds.h += padding * 2.0f;
		}

		return bounds;
	}

	void parseLocationNode(World& rWorld, pugi::xml_node locationNode)
	{
		const std::string name = locationNode.attribute("name").as_string();
		if (!name.empty())
		{

		auto pLocation = std::make_unique<Location>(name, &rWorld);

		f32 locationX = locationNode.attribute("x").as_float(0.0f);
		f32 locationY = locationNode.attribute("y").as_float(0.0f);
		f32 locationW = locationNode.attribute("w").as_float(locationNode.attribute("width").as_float(0.0f));
		f32 locationH = locationNode.attribute("h").as_float(locationNode.attribute("height").as_float(0.0f));

		copyNodeAttributes(locationNode, pLocation->props, { "name", "x", "y", "w", "h", "width", "height", "startup" });

		pLocation->props.setOrg("x", std::to_string(locationX));
		pLocation->props.setOrg("y", std::to_string(locationY));
		if (locationNode.attribute("startup").as_bool(false) && rWorld.props.get("currentLocation").empty())
			rWorld.props.setOrg("currentLocation", pLocation->getId());

		const f32Point locationOrigin(locationX, locationY);
		for (auto child : locationNode.children())
			parseEntityRecursive(child, pLocation.get(), nullptr, name);

		if (locationW > 0.0f && locationH > 0.0f)
			pLocation->setBounds(f32Rectangle(locationX, locationY, locationW, locationH));
		else
			pLocation->setBounds(deriveBoundsFromActors(*pLocation, locationOrigin));

		rWorld.addLocation(std::move(pLocation));
		}
	}
} // namespace

bool IqXmlLoader::loadWorld(World& rWorld, const std::string& rXmlPath)
{
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(rXmlPath.c_str());

	bool retVal = false;
	if (!result)
		std::cerr << "[IqXmlLoader] Error reading " << rXmlPath << ": " << result.description() << std::endl;
	else
	{
		pugi::xml_node gameNode = doc.child("game");
		if (!gameNode)
			std::cerr << "[IqXmlLoader] Missing <game> root in " << rXmlPath << std::endl;
		else
		{
			if (gameNode.attribute("name"))
				rWorld.props.setOrg("name", gameNode.attribute("name").as_string());
			copyNodeAttributes(gameNode, rWorld.props, {});

			pugi::xml_node worldNode = gameNode.child("world");
			if (worldNode)
			{
				copyNodeAttributes(worldNode, rWorld.props, {});
				for (auto locationNode : worldNode.children())
				{
					std::string nodeName = locationNode.name();
					if (nodeName == "location" || nodeName == "room")
						parseLocationNode(rWorld, locationNode);
				}
			}
			else
			{
				for (auto roomNode : gameNode.children("room"))
					parseLocationNode(rWorld, roomNode);
			}

			retVal = !rWorld.getLocations().empty();
			if (!retVal)
				std::cerr << "[IqXmlLoader] No <location> or <room> nodes found in " << rXmlPath << std::endl;
		}
	}

	return retVal;
}

namespace
{
	std::string formatFloat(f32 val)
	{
		std::ostringstream ss;
		ss << val;
		return ss.str();
	}

	void writeActorRecursive(pugi::xml_node& rParentNode, const Actor& rActor)
	{
		const char* tag = rActor.props.getBool("item") ? "item" : "glyph";
		pugi::xml_node node = rParentNode.append_child(tag);
		node.append_attribute("name") = rActor.getName().c_str();
		if (rActor.getId() != rActor.getName())
			node.append_attribute("id") = rActor.getId().c_str();

		f32Point pos = rActor.getPos();
		node.append_attribute("x") = formatFloat(pos.x).c_str();
		node.append_attribute("y") = formatFloat(pos.y).c_str();
		node.append_attribute("w") = formatFloat(rActor.getWidth()).c_str();
		node.append_attribute("h") = formatFloat(rActor.getHeight()).c_str();

		if (rActor.isHidden())
			node.append_attribute("visible") = "false";

		for (const std::string& rKey : rActor.props.allKeys())
		{
			if (rKey != "name" && rKey != "id" && rKey != "x" && rKey != "y" &&
				rKey != "w" && rKey != "h" && rKey != "width" && rKey != "height" &&
				rKey != "container" && rKey != "item" && rKey != "visible" && rKey != "hidden")
			{
				node.append_attribute(rKey.c_str()) = rActor.props.get(rKey).c_str();
			}
		}

		for (const auto& pChild : rActor.getChildren())
		{
			if (pChild)
				writeActorRecursive(node, *pChild);
		}
	}
} // namespace

bool IqXmlLoader::saveWorld(const World& rWorld, const std::string& rXmlPath)
{
	pugi::xml_document doc;
	pugi::xml_node decl = doc.append_child(pugi::node_declaration);
	decl.append_attribute("version") = "1.0";
	decl.append_attribute("encoding") = "UTF-8";

	pugi::xml_node gameNode = doc.append_child("game");
	for (const std::string& rKey : rWorld.props.allKeys())
	{
		if (rKey == "name" || rKey == "version")
			gameNode.append_attribute(rKey.c_str()) = rWorld.props.get(rKey).c_str();
	}

	pugi::xml_node worldNode = gameNode.append_child("world");
	for (const std::string& rKey : rWorld.props.allKeys())
	{
		if (rKey != "name" && rKey != "version")
			worldNode.append_attribute(rKey.c_str()) = rWorld.props.get(rKey).c_str();
	}

	for (const auto& pLoc : rWorld.getLocations())
	{
		if (pLoc)
		{

		pugi::xml_node locNode = worldNode.append_child("location");
		locNode.append_attribute("name") = pLoc->getName().c_str();
		if (pLoc->getId() != pLoc->getName())
			locNode.append_attribute("id") = pLoc->getId().c_str();

		f32Rectangle bounds = pLoc->getBounds();
		locNode.append_attribute("x") = formatFloat(bounds.x).c_str();
		locNode.append_attribute("y") = formatFloat(bounds.y).c_str();
		locNode.append_attribute("w") = formatFloat(bounds.w).c_str();
		locNode.append_attribute("h") = formatFloat(bounds.h).c_str();

		for (const std::string& rKey : pLoc->props.allKeys())
		{
			if (rKey != "name" && rKey != "id" && rKey != "x" && rKey != "y" &&
				rKey != "w" && rKey != "h" && rKey != "width" && rKey != "height")
			{
				locNode.append_attribute(rKey.c_str()) = pLoc->props.get(rKey).c_str();
			}
		}

		for (const auto& pActor : pLoc->getActors())
		{
			if (pActor)
				writeActorRecursive(locNode, *pActor);
		}
		}
	}

	bool saved = doc.save_file(rXmlPath.c_str(), "\t", pugi::format_default, pugi::encoding_utf8);
	if (saved)
		std::cout << "[IqXmlLoader] Saved world to " << rXmlPath << std::endl;
	else
		std::cerr << "[IqXmlLoader] Failed to save world to " << rXmlPath << std::endl;
	return saved;
}
