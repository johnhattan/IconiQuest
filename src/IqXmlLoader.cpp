#include "pch.hpp"

#include "IqXmlLoader.hpp"
#include "iqh.hpp"

namespace
{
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
		if (!rHandler.empty())
			rProps.setOrg("onTap", rHandler);
	}

	void parseDropHandler(const std::string& rHandler, PropertyDictionary& rProps)
	{
		if (!rHandler.empty())
			rProps.setOrg("onDrop", rHandler);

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
	    observer_ptr<Glyph> pParent,
	    const std::string& rContainerName)
	{
		std::string_view nodeName = node.name();
		bool isEntityType = nodeName == "glyph" || nodeName == "entity";
		std::string name = node.attribute("name").as_string();
		if (isEntityType && pLocation && !name.empty())
		{
			f32 relX = node.attribute("x").as_float(0.0f);
			f32 relY = node.attribute("y").as_float(0.0f);
			f32 width = node.attribute("width").as_float(48.0f);
			f32 height = node.attribute("height").as_float(48.0f);

			auto pGlyph = std::make_unique<Glyph>(name, pLocation, f32Point(relX, relY), f32Size(width, height));
			pGlyph->props.setOrg("container", rContainerName);
			pGlyph->props.setOrg("location", pLocation->getName());

			if (node.attribute("visible"))
				pGlyph->setHidden(!node.attribute("visible").as_bool(true));
			else if (node.attribute("hidden"))
				pGlyph->setHidden(node.attribute("hidden").as_bool(false));

			if (node.attribute("glyph"))
				pGlyph->props.setOrg("glyph", stripGlyphExtension(node.attribute("glyph").as_string()));

			copyNodeAttributes(node, pGlyph->props, { "name", "x", "y", "width", "height", "hidden", "visible", "glyph", "location", "onTap", "onDrop" });

			if (node.attribute("onTap"))
				parseTapHandler(node.attribute("onTap").as_string(), pGlyph->props);
			if (node.attribute("onDrop"))
				parseDropHandler(node.attribute("onDrop").as_string(), pGlyph->props);

			observer_ptr<Glyph> pGlyphRaw = pGlyph.get();
			if (pParent)
				pParent->addChild(std::move(pGlyph));
			else
				pLocation->addGlyph(std::move(pGlyph));

			for (auto child : node.children())
				parseEntityRecursive(child, pLocation, pGlyphRaw, name);
		}
	}

	f32Rectangle deriveBoundsFromGlyphs(const Location& rLocation, const f32Point& rLocationOrigin)
	{
		bool hasGlyph = false;
		f32Rectangle bounds;
		for (observer_ptr<Glyph> pGlyph : rLocation.getAllGlyphs())
		{
			if (pGlyph)
			{
				f32Rectangle boundsGlyph = pGlyph->getBounds();
				if (!hasGlyph)
				{
					bounds = boundsGlyph;
					hasGlyph = true;
				}
				else
					bounds = bounds.unionWith(boundsGlyph);
			}
		}

		if (!hasGlyph)
			bounds = f32Rectangle(rLocationOrigin.x - 400.0f, rLocationOrigin.y - 300.0f, 800.0f, 600.0f);
		else
			bounds = bounds.expanded(120.0f);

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
			f32 locationW = locationNode.attribute("width").as_float(0.0f);
			f32 locationH = locationNode.attribute("height").as_float(0.0f);

			copyNodeAttributes(locationNode, pLocation->props, { "name", "x", "y", "width", "height", "startup" });

			pLocation->props.setOrg("x", fmt::to_string(locationX));
			pLocation->props.setOrg("y", fmt::to_string(locationY));

			const f32Point locationOrigin(locationX, locationY);
			for (auto child : locationNode.children())
				parseEntityRecursive(child, pLocation.get(), nullptr, name);

			if (locationW > 0.0f && locationH > 0.0f)
				pLocation->setOrgBounds(f32Rectangle(locationX, locationY, locationW, locationH));
			else
				pLocation->setOrgBounds(deriveBoundsFromGlyphs(*pLocation, locationOrigin));

			rWorld.addLocation(std::move(pLocation));
		}
	}

	void parsePodNode(World& rWorld, pugi::xml_node podNode)
	{
		std::string podName = podNode.attribute("name").as_string();
		observer_ptr<Pod> pPod = rWorld.findPod(podName);
		if (!pPod)
		{
			std::string glyphName = stripGlyphExtension(podNode.attribute("glyph").as_string());
			f32 width = podNode.attribute("width").as_float(220.0f);
			f32 height = podNode.attribute("height").as_float(120.0f);
			rWorld.getPods().push_back(std::make_unique<Pod>(PodCorner::TopRight, width, height, glyphName.empty() ? "_podInventory" : glyphName, "cubicOut"));
			pPod = rWorld.getPods().back().get();
		}

		pPod->definedInMap = true;
		if (!podName.empty())
			pPod->name = podName;
		else if (pPod->name.empty())
			pPod->name = "pod";
		if (podNode.attribute("glyph"))
			pPod->glyphName = stripGlyphExtension(podNode.attribute("glyph").as_string());
		pPod->pWorld = &rWorld;
		if (podNode.attribute("onDrop"))
			pPod->onDrop = podNode.attribute("onDrop").as_string();

		pPod->expandedWidth = podNode.attribute("width").as_float(pPod->expandedWidth);
		pPod->expandedHeight = podNode.attribute("height").as_float(pPod->expandedHeight);
		pPod->corner = podCornerFromAnchors(pPod->corner, podNode.attribute("x").as_string(), podNode.attribute("y").as_string());
		pPod->props = PropertyDictionary();
		copyNodeAttributes(podNode, pPod->props, {});

		pPod->glyphs.clear();
		for (auto slotNode : podNode.children())
		{
			std::string_view nodeName = slotNode.name();
			if (nodeName == "glyph" || nodeName == "entity")
			{
				std::string slotName = slotNode.attribute("name").as_string();
				f32 sx = slotNode.attribute("x").as_float(0.0f);
				f32 sy = slotNode.attribute("y").as_float(0.0f);
				f32 sw = slotNode.attribute("width").as_float(44.0f);
				f32 sh = slotNode.attribute("height").as_float(44.0f);
				auto pSlot = std::make_unique<Glyph>(slotName, pPod.get(), f32Point(sx, sy), f32Size(sw, sh));
				if (slotNode.attribute("glyph"))
					pSlot->props.setOrg("glyph", stripGlyphExtension(slotNode.attribute("glyph").as_string()));
				copyNodeAttributes(slotNode, pSlot->props, { "name", "x", "y", "width", "height", "glyph" });
				pPod->addGlyph(std::move(pSlot));
			}
		}

		std::sort(pPod->glyphs.begin(), pPod->glyphs.end(), [](const std::unique_ptr<Glyph>& pA, const std::unique_ptr<Glyph>& pB) {
			f32Rectangle bA = pA ? pA->getBounds() : f32Rectangle();
			f32Rectangle bB = pB ? pB->getBounds() : f32Rectangle();
			bool retVal = false;
			if (std::abs(bA.y - bB.y) > 0.01f)
				retVal = bA.y < bB.y;
			else if (std::abs(bA.x - bB.x) > 0.01f)
				retVal = bA.x < bB.x;
			else
				retVal = (pA ? pA->getName() : std::string()) < (pB ? pB->getName() : std::string());
			return retVal;
		});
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
					else if (nodeName == "pod")
						parsePodNode(rWorld, locationNode);
				}
			}
			else
			{
				for (auto roomNode : gameNode.children("room"))
					parseLocationNode(rWorld, roomNode);
			}

			for (auto podNode : gameNode.children("pod"))
				parsePodNode(rWorld, podNode);

			retVal = !rWorld.getLocations().empty();
			if (!retVal)
				std::cerr << "[IqXmlLoader] No <location> or <room> nodes found in " << rXmlPath << std::endl;
		}
	}

	return retVal;
}

namespace
{
	void writeGlyphRecursive(pugi::xml_node& rParentNode, const Glyph& rGlyph)
	{
		pugi::xml_node node = rParentNode.append_child("glyph");
		node.append_attribute("name") = rGlyph.getName().c_str();
		if (rGlyph.getId() != rGlyph.getName())
			node.append_attribute("id") = rGlyph.getId().c_str();

		f32Point pos = rGlyph.getPos();
		node.append_attribute("x") = fmt::to_string(pos.x).c_str();
		node.append_attribute("y") = fmt::to_string(pos.y).c_str();
		node.append_attribute("width") = fmt::to_string(rGlyph.getWidth()).c_str();
		node.append_attribute("height") = fmt::to_string(rGlyph.getHeight()).c_str();

		if (rGlyph.isHidden())
			node.append_attribute("visible") = "false";

		for (const std::string& rKey : rGlyph.props.allKeys())
		{
			if (rKey != "name" && rKey != "id" && rKey != "x" && rKey != "y" &&
			    rKey != "width" && rKey != "height" &&
			    rKey != "container" && rKey != "location" && rKey != "visible" && rKey != "hidden")
			{
				node.append_attribute(rKey.c_str()) = rGlyph.props.get(rKey).c_str();
			}
		}

		for (const auto& pChild : rGlyph.getChildren())
		{
			if (pChild)
				writeGlyphRecursive(node, *pChild);
		}
	}

	void writePodNode(pugi::xml_node& rGameNode, const Pod& rPod)
	{
		if (rPod.definedInMap)
		{
			pugi::xml_node podNode = rGameNode.append_child("pod");
			std::string podName = rPod.name.empty() ? "pod" : rPod.name;
			podNode.append_attribute("name") = podName.c_str();
			podNode.append_attribute("glyph") = rPod.glyphName.c_str();
			podNode.append_attribute("width") = fmt::to_string(rPod.expandedWidth).c_str();
			podNode.append_attribute("height") = fmt::to_string(rPod.expandedHeight).c_str();
			auto [xAnchor, yAnchor] = podCornerToAnchors(rPod.corner);
			podNode.append_attribute("x") = xAnchor;
			podNode.append_attribute("y") = yAnchor;
			if (!rPod.onDrop.empty())
				podNode.append_attribute("onDrop") = rPod.onDrop.c_str();

			for (const std::string& rKey : rPod.props.allKeys())
			{
				if (rKey != "name" && rKey != "glyph" && rKey != "width" && rKey != "height" && rKey != "x" && rKey != "y" && rKey != "onDrop")
					podNode.append_attribute(rKey.c_str()) = rPod.props.get(rKey).c_str();
			}

			for (const auto& pSlot : rPod.glyphs)
			{
				if (pSlot)
				{
					pugi::xml_node slotNode = podNode.append_child("glyph");
					if (!pSlot->getName().empty())
						slotNode.append_attribute("name") = pSlot->getName().c_str();
					f32Point sp = pSlot->getPos();
					slotNode.append_attribute("x") = fmt::to_string(sp.x).c_str();
					slotNode.append_attribute("y") = fmt::to_string(sp.y).c_str();
					slotNode.append_attribute("width") = fmt::to_string(pSlot->getWidth()).c_str();
					slotNode.append_attribute("height") = fmt::to_string(pSlot->getHeight()).c_str();
					std::string gName = pSlot->props.get("glyph");
					if (!gName.empty())
						slotNode.append_attribute("glyph") = gName.c_str();

					for (const std::string& rKey : pSlot->props.allKeys())
					{
						if (rKey != "name" && rKey != "x" && rKey != "y" &&
						    rKey != "width" && rKey != "height" && rKey != "glyph")
						{
							slotNode.append_attribute(rKey.c_str()) = pSlot->props.get(rKey).c_str();
						}
					}
				}
			}
		}
	}

	void buildWorldDocument(const World& rWorld, pugi::xml_document& rDoc)
	{
		pugi::xml_node decl = rDoc.append_child(pugi::node_declaration);
		decl.append_attribute("version") = "1.0";
		decl.append_attribute("encoding") = "UTF-8";

		pugi::xml_node gameNode = rDoc.append_child("game");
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
				locNode.append_attribute("x") = fmt::to_string(bounds.x).c_str();
				locNode.append_attribute("y") = fmt::to_string(bounds.y).c_str();
				locNode.append_attribute("width") = fmt::to_string(bounds.w).c_str();
				locNode.append_attribute("height") = fmt::to_string(bounds.h).c_str();

				for (const std::string& rKey : pLoc->props.allKeys())
				{
					if (rKey != "name" && rKey != "id" && rKey != "x" && rKey != "y" &&
					    rKey != "width" && rKey != "height")
					{
						locNode.append_attribute(rKey.c_str()) = pLoc->props.get(rKey).c_str();
					}
				}

				for (const auto& pGlyph : pLoc->getGlyphs())
					if (pGlyph)
						writeGlyphRecursive(locNode, *pGlyph);
			}
		}

		for (const auto& pPod : rWorld.getPods())
		{
			if (pPod)
			{
				const Pod& rPod = *pPod;
				writePodNode(gameNode, rPod);
			}
		}
	}
} // namespace

bool IqXmlLoader::saveWorld(const World& rWorld, const std::string& rXmlPath)
{
	pugi::xml_document doc;
	buildWorldDocument(rWorld, doc);

	bool saved = doc.save_file(rXmlPath.c_str(), "\t", pugi::format_default, pugi::encoding_utf8);
	if (saved)
		std::cout << "[IqXmlLoader] Saved world to " << rXmlPath << std::endl;
	else
		std::cerr << "[IqXmlLoader] Failed to save world to " << rXmlPath << std::endl;
	return saved;
}

bool IqXmlLoader::saveWorldToString(const World& rWorld, std::string& rOutXml)
{
	pugi::xml_document doc;
	buildWorldDocument(rWorld, doc);

	std::ostringstream xmlStream;
	doc.save(xmlStream, "\t", pugi::format_default, pugi::encoding_utf8);
	rOutXml = xmlStream.str();
	return !rOutXml.empty();
}
