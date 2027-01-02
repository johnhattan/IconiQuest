#include "pch.hpp"

#include "iqh.hpp"

namespace
{
	struct TestRunner
	{
		i32 failures = 0;

		bool check(bool condition, std::string_view message)
		{
			if (!condition)
			{
				std::cerr << "[Test Error] " << message << std::endl;
				++failures;
			}
			return condition;
		}
	};

	void testCoreHelpers(TestRunner& rTest)
	{
		f32 fVal = 0.0f;
		rTest.check(tryParseFloat("42.5", fVal) && std::abs(fVal - 42.5f) < 0.001f, "tryParseFloat should parse decimals.");
		rTest.check(tryParseFloat("-100", fVal) && std::abs(fVal + 100.0f) < 0.001f, "tryParseFloat should parse negatives.");
		rTest.check(!tryParseFloat("12abc", fVal), "tryParseFloat should reject trailing garbage.");
		rTest.check(!tryParseFloat("", fVal), "tryParseFloat should reject empty strings.");

		i32 iVal = 0;
		rTest.check(tryParseInt("-7", iVal) && iVal == -7, "tryParseInt should parse negative integers.");
		rTest.check(!tryParseInt("3.5", iVal), "tryParseInt should reject floats.");

		rTest.check(trim("  hello world \t\n") == "hello world", "trim should strip surrounding whitespace.");
		rTest.check(equalsIgnoreCase("PodName", "podname"), "equalsIgnoreCase should match case-insensitively.");
		rTest.check(!equalsIgnoreCase("abc", "abcd"), "equalsIgnoreCase should reject mismatched lengths.");
		rTest.check(encodeUtf8(0xF0AC) == "\xEF\x82\xAC", "encodeUtf8 should encode 3-byte BMP codepoints.");

		Color c = Color::fromHex("#336699");
		rTest.check(c.r == 0x33 && c.g == 0x66 && c.b == 0x99 && c.a == 0xFF, "Color::fromHex should parse 6-digit hex.");
		rTest.check(c.toHex() == "#336699", "Color::toHex should format opaque colors as 6-digit hex.");

		Color ca = Color::fromHex("#11223380");
		rTest.check(ca.r == 0x11 && ca.g == 0x22 && ca.b == 0x33 && ca.a == 0x80, "Color::fromHex should parse 8-digit hex.");
		rTest.check(ca.toHex() == "#11223380", "Color::toHex should format translucent colors as 8-digit hex.");

		u32 faCode = 0;
		rTest.check(FontAwesome::findIcon("air-freshener", faCode) && faCode == 0xF5D0, "FontAwesome::findIcon should locate known icon.");
		rTest.check(!FontAwesome::hasIcon("definitely-not-a-real-icon"), "FontAwesome::hasIcon should reject unknown icons.");

		rTest.check(GlyphCache::instance().getTexture("_podPanel", 64, 64) != nullptr, "_podPanel.svg 9-slice texture should load cleanly.");
		rTest.check(GlyphCache::instance().getTexture("_noteBubble", 64, 64) != nullptr, "_noteBubble.svg 9-slice texture should load cleanly.");
	}

	void testMansionGameplay(World& rWorld, TestRunner& rTest)
	{
		observer_ptr<Location> startupLocation = rWorld.getCurrentLocation();
		if (rTest.check(!rWorld.getLocations().empty(), "Mansion XML contains no locations.") &&
		    rTest.check(startupLocation != nullptr, "World has no current location after loading."))
		{
			observer_ptr<Location> expectedStartup = rWorld.findLocation("part1");
			rTest.check(expectedStartup && startupLocation == expectedStartup, "World currentLocation should resolve to part1.");
			rTest.check(rWorld.getProps().get("currentLocation") == "part1", "World currentLocation property should be part1 after loading.");

			if (expectedStartup)
			{
				observer_ptr<Glyph> rug = expectedStartup->findGlyph("glyphRug");
				observer_ptr<Glyph> key = expectedStartup->findGlyph("key-skeleton");
				if (rTest.check(rug && key, "Missing expected mansion part1 entities (glyphRug/key-skeleton)."))
				{
					rTest.check(key->isHidden(), "key-skeleton should be hidden on startup.");

					rug->onTap(1);
					AnimationManager::instance().update(1.0f);
					rTest.check(
					    std::abs(rug->getPos().x - (rug->getOrgPos().x - 100.0f)) <= 0.01f &&
					        std::abs(rug->getPos().y - (rug->getOrgPos().y + 50.0f)) <= 0.01f &&
					        !key->isHidden(),
					    "Rug tap should move relatively and reveal its key.");

					rug->onTap(1);
					AnimationManager::instance().update(1.0f);
					rTest.check(
					    std::abs(rug->getPos().x - rug->getOrgPos().x) <= 0.01f &&
					        std::abs(rug->getPos().y - rug->getOrgPos().y) <= 0.01f &&
					        !key->isHidden(),
					    "Second rug tap should move it back without hiding the key.");
				}

				observer_ptr<Glyph> table = expectedStartup->findGlyph("glyphTable");
				observer_ptr<Glyph> instructions = expectedStartup->findGlyph("glyphNoteInstructions");
				observer_ptr<Glyph> copyright = expectedStartup->findGlyph("copyright");
				if (rTest.check(table && instructions && copyright, "Missing expected mansion revealer entities."))
				{
					rTest.check(!table->props.has("revealed"), "Legacy reveal state should not be derived while loading.");

					table->onTap(1);
					rTest.check(!instructions->isHidden() && copyright->isHidden(), "First tap should reveal only glyphNoteInstructions.");

					table->onTap(1);
					rTest.check(!instructions->isHidden() && !copyright->isHidden(), "Second tap should reveal copyright and keep both reveals permanent.");

					table->onTap(1);
					rTest.check(!instructions->isHidden() && !copyright->isHidden(), "reversible=false reveals must remain visible after further taps.");
				}
			}

			rWorld.changeLocation("part2", 0.0f);
			rTest.check(
			    rWorld.getCurrentLocation() == rWorld.findLocation("part2") &&
			        rWorld.getProps().get("currentLocation") == "part2",
			    "currentLocation should follow the active location.");
			rWorld.changeLocation("part1", 0.0f);
		}
	}

	void testTildeBasicInterpreter(World& rWorld, TestRunner& rTest)
	{
		observer_ptr<Location> testLocation = rWorld.findLocation("part1");
		if (rTest.check(testLocation != nullptr, "Missing part1 location for interpreter test."))
		{
			auto pMouse = std::make_unique<Glyph>("glyphMouse", testLocation, f32Point(300.0f, 300.0f), f32Size(48.0f, 48.0f));
			observer_ptr<Glyph> pMouseRaw = pMouse.get();
			testLocation->addGlyph(std::move(pMouse));

			auto pScriptRunner = std::make_unique<Glyph>("glyphScriptRunner", testLocation, f32Point(250.0f, 300.0f), f32Size(48.0f, 48.0f));
			observer_ptr<Glyph> pScriptRunnerRaw = pScriptRunner.get();
			pScriptRunnerRaw->props.set("onTap",
			    "rem basic local variable math and property checks;\n"
			    "x = -100\n"
			    "glyphMouse.visible = true\n"
			    "IF glyphMouse.pos == nil\n"
			    "\tglyphMouse.pos = 7\n"
			    "ENDIF\n"
			    "IF glyphMouse.visible == true\n"
			    "\tx = x - 50\n"
			    "ENDIF\n"
			    "glyphMouse.moveRelative x 0 { reversible=false ease=linear }");
			testLocation->addGlyph(std::move(pScriptRunner));

			pScriptRunnerRaw->onTap(1);
			AnimationManager::instance().update(1.0f);
			f32 expectedMouseX = pMouseRaw->getOrgPos().x - 150.0f;
			rTest.check(
			    std::abs(pMouseRaw->getPos().x - expectedMouseX) <= 0.01f &&
			        std::abs(pMouseRaw->getPos().y - pMouseRaw->getOrgPos().y) <= 0.01f,
			    "Script interpreter should support locals, IF checks, and glyphName.command dispatch.");
			rTest.check(pMouseRaw->props.get("visible", "") == "true", "Script property assignment should set glyph properties.");
			rTest.check(pMouseRaw->props.get("pos", "") == "7", "Script nil comparisons should detect unset properties.");

			// Operators (<=, >=, and, or, not) and WHILE loop regression test
			CommandRegistry::instance().execute(
			    "n = 0; sum = 0; "
			    "while n <= 4; n = n + 1; sum = sum + n; endwhile; "
			    "if sum >= 15 and not sum < 10; glyphMouse.loopSum = sum; endif;",
			    rWorld, *pMouseRaw);
			rTest.check(pMouseRaw->props.get("loopSum", "") == "15", "Script interpreter should evaluate <=, >=, and, not, and WHILE loops.");

			// Assignment with comparator inside quoted RHS, this.<cmd>, and toggle <prop>
			CommandRegistry::instance().execute(
			    "this.noteExpr = 'a == b'; this.toggle visible;",
			    rWorld, *pMouseRaw);
			rTest.check(pMouseRaw->props.get("noteExpr", "") == "a == b", "Assignment should allow comparators inside single-quoted RHS.");
			rTest.check(pMouseRaw->isHidden(), "this.toggle visible should flip visible from default true to false.");
			CommandRegistry::instance().execute("this.toggle visible", rWorld, *pMouseRaw);
			rTest.check(!pMouseRaw->isHidden(), "Second this.toggle visible should flip visible back to true.");

			// has anything / has any child check
			CommandRegistry::instance().execute(
			    "if not glyphMouse.has anything; glyphMouse.emptyBefore = true; endif;",
			    rWorld, *pMouseRaw);
			rTest.check(pMouseRaw->props.getBool("emptyBefore", false), "has anything should be false when glyph has no children.");

			auto pBadge = std::make_unique<Glyph>("glyphBadge", testLocation, f32Point(0.0f, 0.0f), f32Size(16.0f, 16.0f));
			pMouseRaw->addChild(std::move(pBadge));
			CommandRegistry::instance().execute(
			    "if glyphMouse.has anything and glyphMouse.has any; glyphMouse.filledAfter = true; endif;",
			    rWorld, *pMouseRaw);
			rTest.check(pMouseRaw->props.getBool("filledAfter", false), "has anything / has any should be true when glyph has children.");

			// Static script validator checks
			std::vector<std::string> lintErrors;
			std::vector<std::string> lintWarnings;
			rTest.check(CommandRegistry::instance().validateScript("if x == 1; go part2 { time=1 }; endif;", lintErrors, lintWarnings) && lintWarnings.empty(),
			    "validateScript should accept valid tilde-BASIC scripts.");
			rTest.check(!CommandRegistry::instance().validateScript("if x == 1; go part2;", lintErrors, lintWarnings) && !lintErrors.empty(),
			    "validateScript should flag missing ENDIF.");
			rTest.check(CommandRegistry::instance().validateScript("bogusCmd 123;", lintErrors, lintWarnings) && !lintWarnings.empty(),
			    "validateScript should warn on unknown commands.");

			auto pLegacySyntaxRunner = std::make_unique<Glyph>("glyphLegacySyntaxRunner", testLocation, f32Point(220.0f, 300.0f), f32Size(48.0f, 48.0f));
			observer_ptr<Glyph> pLegacySyntaxRunnerRaw = pLegacySyntaxRunner.get();
			pLegacySyntaxRunnerRaw->props.set("onTap", "glyphMouse.moveRelative -25 0 ease=linear");
			testLocation->addGlyph(std::move(pLegacySyntaxRunner));
			pLegacySyntaxRunnerRaw->onTap(1);
			AnimationManager::instance().update(1.0f);
			rTest.check(
			    std::abs(pMouseRaw->getPos().x - expectedMouseX) <= 0.01f &&
			        std::abs(pMouseRaw->getPos().y - pMouseRaw->getOrgPos().y) <= 0.01f,
			    "Inline key=value command options should be rejected; use { key=value }.");

			auto pDoubleQuoteRunner = std::make_unique<Glyph>("glyphDoubleQuoteRunner", testLocation, f32Point(210.0f, 300.0f), f32Size(48.0f, 48.0f));
			observer_ptr<Glyph> pDoubleQuoteRunnerRaw = pDoubleQuoteRunner.get();
			pDoubleQuoteRunnerRaw->props.set("onTap", "glyphMouse.testValue = \"bad\"");
			testLocation->addGlyph(std::move(pDoubleQuoteRunner));
			pDoubleQuoteRunnerRaw->onTap(1);
			rTest.check(!pMouseRaw->props.has("testValue"), "tilde-BASIC should reject double-quote string delimiters; use single quotes.");

			std::string compactScript = "if glyphMouse.pos == nil; glyphMouse.pos = 1; else; glyphMouse.pos = 2; endif;";
			std::string formattedScript = formatCode(compactScript);
			std::string unformattedScript = unformatCode(formattedScript);
			rTest.check(unformattedScript == compactScript, "formatCode/unformatCode should preserve script structure.");

			std::string remScript = "x = 1; rem this is a one-line comment; y = 2;";
			rTest.check(unformatCode(remScript) == remScript, "unformatCode should preserve rem statements.");
			rTest.check(formatCode(remScript).find("rem this is a one-line comment;") != std::string::npos, "formatCode should preserve rem statements.");

			// Drop-consumption safety test (must not UAF when consumed)
			auto pReceiver = std::make_unique<Glyph>("glyphConsumer", testLocation, f32Point(100.0f, 100.0f), f32Size(48.0f, 48.0f));
			pReceiver->props.setOrg("toggleTrigger", "glyphConsumable");
			pReceiver->props.setOrg("toggleTriggerKeep", "false");
			observer_ptr<Glyph> pReceiverRaw = pReceiver.get();
			testLocation->addGlyph(std::move(pReceiver));

			auto pConsumable = std::make_unique<Glyph>("glyphConsumable", testLocation, f32Point(120.0f, 100.0f), f32Size(48.0f, 48.0f));
			observer_ptr<Glyph> pConsumableRaw = pConsumable.get();
			testLocation->addGlyph(std::move(pConsumable));

			rTest.check(rWorld.containsGlyph(pConsumableRaw), "Consumable glyph should exist in world before drop.");
			rTest.check(pReceiverRaw->onDrop(pConsumableRaw), "Consumer glyph should accept matching trigger on drop.");
			rTest.check(!rWorld.containsGlyph(pConsumableRaw), "Consumed glyph should be removed from world after drop.");
		}
	}

	void testXmlRoundTrip(const World& rWorld, TestRunner& rTest)
	{
		std::string savedXml;
		rTest.check(IqXmlLoader::saveWorldToString(rWorld, savedXml) && !savedXml.empty(), "saveWorldToString should serialize non-empty XML.");
		pugi::xml_document doc;
		pugi::xml_parse_result parsed = doc.load_string(savedXml.c_str());
		rTest.check(static_cast<bool>(parsed), "Serialized world XML should parse cleanly.");
		if (parsed)
		{
			usize xmlLocationCount = 0;
			pugi::xml_node worldNode = doc.child("game").child("world");
			for (auto locNode : worldNode.children("location"))
			{
				(void)locNode;
				++xmlLocationCount;
			}
			rTest.check(xmlLocationCount == rWorld.getLocations().size(), "Serialized XML should preserve all locations.");
		}
	}
	void lintContainerScripts(const std::string& rGameName, const std::string& rScope, const PropertyDictionary& rProps, TestRunner& rTest, usize& rWarningCount)
	{
		static constexpr std::array<std::string_view, 6> kScriptProps = {
			"onTap", "onDrop", "onDrag", "onEnter", "onPodOpen", "onPodClose"
		};
		for (std::string_view propView : kScriptProps)
		{
			std::string propKey(propView);
			std::string script = rProps.get(propKey);
			if (!script.empty())
			{
				std::vector<std::string> errors;
				std::vector<std::string> warnings;
				bool valid = CommandRegistry::instance().validateScript(script, errors, warnings);
				for (const std::string& rErr : errors)
					rTest.check(false, fmt::format("[{}:{}] {}: {}", rGameName, rScope, propKey, rErr));
				for (const std::string& rWarn : warnings)
				{
					std::cout << "[Script Lint Warning] [" << rGameName << ":" << rScope << "] " << propKey << ": " << rWarn << std::endl;
					++rWarningCount;
				}
				(void)valid;
			}
		}
	}
} // namespace

i32 validateAllMaps(const std::filesystem::path& rAssetsRoot)
{
	TestRunner test;
	usize mapsChecked = 0;
	usize scriptWarnings = 0;

	if (test.check(std::filesystem::exists(rAssetsRoot), "Assets root directory does not exist."))
	{
		std::vector<std::filesystem::path> mapPaths;
		for (const auto& rEntry : std::filesystem::directory_iterator(rAssetsRoot))
		{
			if (rEntry.is_directory())
			{
				std::filesystem::path candidate = rEntry.path() / "_map.xml";
				if (std::filesystem::exists(candidate))
					mapPaths.push_back(candidate);
			}
		}
		std::sort(mapPaths.begin(), mapPaths.end());

		for (const auto& rMapPath : mapPaths)
		{
			std::string gameName = rMapPath.parent_path().filename().string();
			World probeWorld;
			probeWorld.setGameAssetsRoot(rAssetsRoot.string());
			probeWorld.setCurrentGame(gameName);
			bool loaded = probeWorld.load(rMapPath.string(), rAssetsRoot.string());
			test.check(loaded, fmt::format("Failed to load map '{}'.", rMapPath.string()));
			if (loaded)
			{
				test.check(!probeWorld.getLocations().empty(), fmt::format("Map '{}' has no locations.", gameName));
				std::string xmlOut;
				test.check(IqXmlLoader::saveWorldToString(probeWorld, xmlOut) && !xmlOut.empty(),
				    fmt::format("Map '{}' failed XML round-trip serialization.", gameName));

				for (const auto& pLoc : probeWorld.getLocations())
				{
					if (pLoc)
					{
						lintContainerScripts(gameName, pLoc->getName(), pLoc->props, test, scriptWarnings);
						for (observer_ptr<Glyph> pGlyph : pLoc->getAllGlyphs())
						{
							if (pGlyph)
								lintContainerScripts(gameName, pLoc->getName() + "/" + pGlyph->getName(), pGlyph->props, test, scriptWarnings);
						}
					}
				}
				for (const auto& pPod : probeWorld.getPods())
				{
					if (pPod)
					{
						lintContainerScripts(gameName, "pod:" + pPod->name, pPod->props, test, scriptWarnings);
						for (observer_ptr<Glyph> pGlyph : pPod->getAllGlyphs())
						{
							if (pGlyph)
								lintContainerScripts(gameName, "pod:" + pPod->name + "/" + pGlyph->getName(), pGlyph->props, test, scriptWarnings);
						}
					}
				}

				++mapsChecked;
			}
		}

		test.check(mapsChecked > 0, "No _map.xml bundles found under assets/.");
	}

	if (test.failures == 0)
		std::cout << "[IconiQuest] Map validation passed: " << mapsChecked << " map bundle(s) loaded, serialized, and linted cleanly (" << scriptWarnings << " warning(s))." << std::endl;

	return (test.failures == 0) ? 0 : 1;
}

i32 runHeadlessTests(World& rWorld, const std::filesystem::path& rAssetsRoot)
{
	TestRunner test;
	testCoreHelpers(test);
	testMansionGameplay(rWorld, test);
	testTildeBasicInterpreter(rWorld, test);
	testXmlRoundTrip(rWorld, test);

	i32 mapResult = validateAllMaps(rAssetsRoot);
	if (mapResult != 0)
		++test.failures;

	if (test.failures == 0)
		std::cout << "[IconiQuest] Headless test passed: World currentLocation, moverelative, staged reveal, nested glyphs, and interpreter scripting are valid." << std::endl;

	return (test.failures == 0) ? 0 : 1;
}
