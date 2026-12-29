#include "pch.hpp"

#include "iqh.hpp"

namespace
{
	SDL_WindowID getEventWindowID(const SDL_Event& rEvent)
	{
		SDL_WindowID retVal = 0;
		switch (rEvent.type)
		{
			case SDL_EVENT_MOUSE_MOTION:
				retVal = rEvent.motion.windowID;
				endcase;
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
				retVal = rEvent.button.windowID;
				endcase;
			case SDL_EVENT_MOUSE_WHEEL:
				retVal = rEvent.wheel.windowID;
				endcase;
			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
				retVal = rEvent.key.windowID;
				endcase;
			case SDL_EVENT_TEXT_INPUT:
			case SDL_EVENT_TEXT_EDITING:
				retVal = rEvent.text.windowID;
				endcase;
			default:
				if (rEvent.type >= SDL_EVENT_WINDOW_FIRST && rEvent.type <= SDL_EVENT_WINDOW_LAST)
					retVal = rEvent.window.windowID;
				endcase;
		}
		return retVal;
	}

	std::vector<std::filesystem::path> candidateAssetRoots()
	{
		std::vector<std::filesystem::path> roots;

		roots.push_back(std::filesystem::current_path());

		const char* basePathRaw = SDL_GetBasePath();
		if (basePathRaw)
		{
			std::filesystem::path basePath(basePathRaw);
			roots.push_back(basePath);
			roots.push_back(basePath / "..");
		}

		roots.push_back(std::filesystem::path("org").lexically_normal());
		roots.push_back(std::filesystem::path("..").lexically_normal());

		return roots;
	}

	std::filesystem::path resolveAssetsRoot()
	{
		std::filesystem::path retVal("assets");
		const auto& roots = candidateAssetRoots();
		for (usize i = 0; (i < roots.size()) && retVal == std::filesystem::path("assets"); ++i)
		{
			auto& root = roots[i];
			auto assetsPath = (root / "assets").lexically_normal();
			if (std::filesystem::exists(assetsPath / "_default"))
				retVal = assetsPath;
		}
		return retVal;
	}

	std::filesystem::path resolveMapPath(const std::string& gameName)
	{
		auto assetsRoot = resolveAssetsRoot();
		std::string mapFileName = "_map.xml";
		std::filesystem::path retVal;

		if (gameName.empty() || gameName == "_default")
			retVal = assetsRoot / "_default" / mapFileName;
		else
			retVal = assetsRoot / gameName / mapFileName;

		return retVal;
	}

	std::string getDefaultFontPath()
	{
		auto assetsRoot = resolveAssetsRoot();
		return (assetsRoot / "_default" / "fonts" / "SourceSansPro-Black.ttf").string();
	}

	std::string capitalizeFirst(std::string value)
	{
		if (!value.empty())
			value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
		return value;
	}

	std::string buildWindowTitle(const World& rWorld, bool worldOverview = false)
	{
		std::string worldName = rWorld.props.get("title");
		if (worldName.empty())
			worldName = rWorld.props.get("name");
		if (worldName.empty())
			worldName = capitalizeFirst(rWorld.getCurrentGame());

		const std::string prefix = "IconiQuest ";
		if (worldName.rfind(prefix, 0) == 0)
			worldName = worldName.substr(prefix.size());

		std::string title = worldName.empty() ? "IconiQuest" : ("IconiQuest " + worldName);

		bool showLocation = rWorld.props.getBool("showLocationInTitle", true) && !rWorld.props.getBool("hideLocationInTitle", false);
		observer_ptr<Location> pLoc = rWorld.getCurrentLocation();
		if (showLocation && pLoc && !worldOverview)
		{
			std::string locName = pLoc->props.get("title");
			if (locName.empty())
				locName = capitalizeFirst(pLoc->getName());
			if (!locName.empty())
				title += " - " + locName;
		}
		return title;
	}

} // namespace

i32 main(i32 argc, char* argv[])
{
	CommandRegistry::instance().registerDefaultCommands();
	i32 retVal = 0;

	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS))
	{
		std::cerr << "Failed to init SDL3: " << SDL_GetError() << std::endl;
		retVal = 1;
	}
	else
	{
		i32 windowWidth = 800;
		i32 windowHeight = 600;

		SDL_Window* window = SDL_CreateWindow(
		    "IconiQuest Engine (SDL3 + ImGui)",
		    windowWidth,
		    windowHeight,
		    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);

		if (!window)
		{
			std::cerr << "Failed to create SDL3 window: " << SDL_GetError() << std::endl;
			retVal = 1;
		}
		else
		{
			// Try to set mouse focus
			SDL_RaiseWindow(window);
			SDL_SetWindowMouseGrab(window, false); // Don't confine mouse, just track it

			SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);
			if (!renderer)
			{
				std::cerr << "Failed to create SDL3 renderer: " << SDL_GetError() << std::endl;
				retVal = 1;
			}
			else
			{
				SDL_SetRenderVSync(renderer, 1);

				IMGUI_CHECKVERSION();
				ImGui::CreateContext();
				ImGuiIO& io = ImGui::GetIO();
				io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
				ImGui::StyleColorsDark();
				loadEditorFonts(resolveAssetsRoot());

				ImGuiStyle& style = ImGui::GetStyle();
				style.WindowRounding = 6.0f;
				style.FrameRounding = 4.0f;
				style.PopupRounding = 4.0f;

				ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
				ImGui_ImplSDLRenderer3_Init(renderer);
				ImGuiContext* gameContext = ImGui::GetCurrentContext();
				f32 gameDpiScale = 1.0f;
				applyImGuiDpiScale(resolveDpiScale(window, renderer), gameDpiScale);
				EditorWindowState editorWin;
				editorWin.assetsRoot = resolveAssetsRoot();
				EditorPrefs startupEditorPrefs = loadEditorPrefs();
				editorWin.preferPoppedOut = startupEditorPrefs.poppedOut;
				editorWin.popoutWinX = startupEditorPrefs.popoutWinX;
				editorWin.popoutWinY = startupEditorPrefs.popoutWinY;
				editorWin.popoutWinW = startupEditorPrefs.popoutWinW;
				editorWin.popoutWinH = startupEditorPrefs.popoutWinH;

				std::string defaultGame = "_default";
				std::string currentGame = defaultGame;
				bool headlessTest = false;
				bool debugVisible = false;
				for (i32 i = 1; i < argc; ++i)
				{
					std::string arg = argv[i];
					if (arg == "--mansion")
					{
						currentGame = "mansion";
					}
					else if (arg == "--dino")
					{
						currentGame = "dino";
					}
					else if (arg == "--debug")
					{
						debugVisible = true;
					}
					else if (arg == "--test")
					{
						headlessTest = true;
						currentGame = "mansion";
					}
				}

				auto assetsRoot = resolveAssetsRoot();
				std::string defaultFontPath = getDefaultFontPath();

				GlyphCache::instance().init(renderer, (assetsRoot / "_default" / "images").string());
				GlyphCache::instance().setGameAssetsRoot(assetsRoot.string());
				GlyphCache::instance().setCurrentGame(currentGame);
				AudioEngine::instance().init((assetsRoot / "_default" / "sounds").string());
				AudioEngine::instance().setGameAssetsRoot(assetsRoot.string());
				AudioEngine::instance().setCurrentGame(currentGame);
				FontEngine::instance().init(defaultFontPath, 16);

				World world;

				// Keep viewport at logical size for game logic and input
				world.getCamera().setViewportSize(f32Size((f32)windowWidth, (f32)windowHeight));

				// But track the physical size for rendering operations
				i32 renderWidth = windowWidth, renderHeight = windowHeight;
				SDL_GetCurrentRenderOutputSize(renderer, &renderWidth, &renderHeight);
				world.getCamera().setPhysicalViewportSize(f32Size((f32)renderWidth, (f32)renderHeight));

				world.setGameAssetsRoot(assetsRoot.string());
				world.setCurrentGame(currentGame);

				std::string mapPath = resolveMapPath(currentGame).string();
				std::cout << "[IconiQuest] Loading " << mapPath << " ..." << std::endl;
				if (!world.load(mapPath, assetsRoot.string()))
				{
					std::cerr << "[IconiQuest] Warning: Could not load initial map. Check assets directory." << std::endl;
					retVal = 1;
				}
				else
				{
					std::cout << "[IconiQuest] Successfully loaded map with " << world.getLocations().size() << " locations!" << std::endl;
					for (const auto& loc : world.getLocations())
					{
						std::cout << "  - Location '" << loc->getName() << "' with " << loc->getAllGlyphs().size() << " glyphs (" << loc->getGlyphs().size() << " root). Bounds: ["
						          << loc->getBounds().x << ", " << loc->getBounds().y << ", " << loc->getBounds().w << ", " << loc->getBounds().h << "]" << std::endl;
					}

					if (headlessTest)
					{
						observer_ptr<Location> startupLocation = world.getCurrentLocation();
						if (world.getLocations().empty())
						{
							std::cerr << "[Test Error] Mansion XML contains no locations." << std::endl;
							retVal = 1;
						}
						else if (!startupLocation)
						{
							std::cerr << "[Test Error] World has no current location after loading." << std::endl;
							retVal = 1;
						}
						else
						{
							observer_ptr<Location> expectedStartup = world.findLocation("part1");
							if (!expectedStartup || startupLocation != expectedStartup)
							{
								std::cerr << "[Test Error] World currentLocation should resolve to part1." << std::endl;
								retVal = 1;
							}
							else if (world.getProps().get("currentLocation") != "part1")
							{
								std::cerr << "[Test Error] World currentLocation property should be part1 after loading." << std::endl;
								retVal = 1;
							}
							else
							{
								observer_ptr<Glyph> rug = expectedStartup->findGlyph("glyphRug");
								observer_ptr<Glyph> key = expectedStartup->findGlyph("key-skeleton");
								if (!rug || !key)
								{
									std::cerr << "[Test Error] Missing expected mansion part1 entities (glyphRug/key-skeleton)." << std::endl;
									retVal = 1;
								}
								else if (!key->isHidden())
								{
									std::cerr << "[Test Error] key-skeleton should be hidden on startup." << std::endl;
									retVal = 1;
								}
								else
								{
									rug->onTap(1);
									AnimationManager::instance().update(1.0f);
									if (std::abs(rug->getPos().x - (rug->getOrgPos().x - 100.0f)) > 0.01f ||
									    std::abs(rug->getPos().y - (rug->getOrgPos().y + 50.0f)) > 0.01f ||
									    key->isHidden())
									{
										std::cerr << "[Test Error] Rug tap should move relatively and reveal its key." << std::endl;
										retVal = 1;
									}
									else
									{
										rug->onTap(1);
										AnimationManager::instance().update(1.0f);
										if (std::abs(rug->getPos().x - rug->getOrgPos().x) > 0.01f ||
										    std::abs(rug->getPos().y - rug->getOrgPos().y) > 0.01f ||
										    key->isHidden())
										{
											std::cerr << "[Test Error] Second rug tap should move it back without hiding the key." << std::endl;
											retVal = 1;
										}
									}

									if (retVal == 0)
									{
										observer_ptr<Glyph> table = expectedStartup->findGlyph("glyphTable");
										observer_ptr<Glyph> instructions = expectedStartup->findGlyph("glyphNoteInstructions");
										observer_ptr<Glyph> copyright = expectedStartup->findGlyph("copyright");
										if (!table || !instructions || !copyright)
										{
											std::cerr << "[Test Error] Missing expected mansion revealer entities." << std::endl;
											retVal = 1;
										}
										else
										{
											if (table->props.has("revealed"))
											{
												std::cerr << "[Test Error] Legacy reveal state should not be derived while loading." << std::endl;
												retVal = 1;
											}
											else
											{
												table->onTap(1);
												if (instructions->isHidden() || !copyright->isHidden())
												{
													std::cerr << "[Test Error] First tap should reveal only glyphNoteInstructions." << std::endl;
													retVal = 1;
												}
												else
												{
													table->onTap(1);
													if (instructions->isHidden() || copyright->isHidden())
													{
														std::cerr << "[Test Error] Second tap should reveal copyright and keep both reveals permanent." << std::endl;
														retVal = 1;
													}
													else
													{
														table->onTap(1);
														if (instructions->isHidden() || copyright->isHidden())
														{
															std::cerr << "[Test Error] reversible=false reveals must remain visible after further taps." << std::endl;
															retVal = 1;
														}
														else
														{
															world.changeLocation("part2", 0.0f);
															if (world.getCurrentLocation() != world.findLocation("part2") ||
															    world.getProps().get("currentLocation") != "part2")
															{
																std::cerr << "[Test Error] currentLocation should follow the active location." << std::endl;
																retVal = 1;
															}
															else
															{
																world.changeLocation("part1", 0.0f);
																observer_ptr<Location> testLocation = world.findLocation("part1");
																if (!testLocation)
																{
																	std::cerr << "[Test Error] Missing part1 location for interpreter test." << std::endl;
																	retVal = 1;
																}
																else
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
																	if (std::abs(pMouseRaw->getPos().x - expectedMouseX) > 0.01f ||
																	    std::abs(pMouseRaw->getPos().y - pMouseRaw->getOrgPos().y) > 0.01f)
																	{
																		std::cerr << "[Test Error] Script interpreter should support locals, IF checks, and glyphName.command dispatch." << std::endl;
																		retVal = 1;
																	}
																	else if (pMouseRaw->props.get("visible", "") != "true")
																	{
																		std::cerr << "[Test Error] Script property assignment should set glyph properties." << std::endl;
																		retVal = 1;
																	}
																	else if (pMouseRaw->props.get("pos", "") != "7")
																	{
																		std::cerr << "[Test Error] Script nil comparisons should detect unset properties." << std::endl;
																		retVal = 1;
																	}
																	else
																	{
																		auto pLegacySyntaxRunner = std::make_unique<Glyph>("glyphLegacySyntaxRunner", testLocation, f32Point(220.0f, 300.0f), f32Size(48.0f, 48.0f));
																		observer_ptr<Glyph> pLegacySyntaxRunnerRaw = pLegacySyntaxRunner.get();
																		pLegacySyntaxRunnerRaw->props.set("onTap", "glyphMouse.moveRelative -25 0 ease=linear");
																		testLocation->addGlyph(std::move(pLegacySyntaxRunner));
																		pLegacySyntaxRunnerRaw->onTap(1);
																		AnimationManager::instance().update(1.0f);
																		if (std::abs(pMouseRaw->getPos().x - expectedMouseX) > 0.01f ||
																		    std::abs(pMouseRaw->getPos().y - pMouseRaw->getOrgPos().y) > 0.01f)
																		{
																			std::cerr << "[Test Error] Inline key=value command options should be rejected; use { key=value }." << std::endl;
																			retVal = 1;
																		}
																		else
																		{
																			auto pDoubleQuoteRunner = std::make_unique<Glyph>("glyphDoubleQuoteRunner", testLocation, f32Point(210.0f, 300.0f), f32Size(48.0f, 48.0f));
																			observer_ptr<Glyph> pDoubleQuoteRunnerRaw = pDoubleQuoteRunner.get();
																			pDoubleQuoteRunnerRaw->props.set("onTap", "glyphMouse.testValue = \"bad\"");
																			testLocation->addGlyph(std::move(pDoubleQuoteRunner));
																			pDoubleQuoteRunnerRaw->onTap(1);
																			if (pMouseRaw->props.has("testValue"))
																			{
																				std::cerr << "[Test Error] tilde-BASIC should reject double-quote string delimiters; use single quotes." << std::endl;
																				retVal = 1;
																			}
																			else
																			{
																				std::string compactScript = "if glyphMouse.pos == nil; glyphMouse.pos = 1; else; glyphMouse.pos = 2; endif;";
																				std::string formattedScript = formatCode(compactScript);
																				std::string unformattedScript = unformatCode(formattedScript);
																				if (unformattedScript != compactScript)
																				{
																					std::cerr << "[Test Error] formatCode/unformatCode should preserve script structure." << std::endl;
																					retVal = 1;
																				}
																				else
																				{
																					std::string remScript = "x = 1; rem this is a one-line comment; y = 2;";
																					if (unformatCode(remScript) != "x = 1; rem this is a one-line comment; y = 2;")
																					{
																						std::cerr << "[Test Error] unformatCode should preserve rem statements." << std::endl;
																						retVal = 1;
																					}
																					else if (formatCode(remScript).find("rem this is a one-line comment;") == std::string::npos)
																					{
																						std::cerr << "[Test Error] formatCode should preserve rem statements." << std::endl;
																						retVal = 1;
																					}
																					else
																					{
																						std::cout << "[IconiQuest] Headless test passed: World currentLocation, moverelative, staged reveal, nested glyphs, and interpreter scripting are valid." << std::endl;
																						retVal = 0;
																					}
																				}
																			}
																		}
																	}
																}
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
					else
					{
						bool running = true;
						if (debugVisible && editorWin.preferPoppedOut && !editorWin.poppedOut)
							editorWin.open();
						std::string lastWindowTitle = buildWindowTitle(world);
						SDL_SetWindowTitle(window, lastWindowTitle.c_str());
						auto lastTime = std::chrono::high_resolution_clock::now();

						u64 lastClickTime = 0;
						const u64 doubleClickThresholdMs = 350;
						// Track mouse button state from previous frame for polling-based detection
						SDL_MouseButtonFlags prevMouseState = 0;
						f32 prevMouseX = 0.0f;
						f32 prevMouseY = 0.0f;
						bool editorDragging = false;
						f32Point editorDragOffset(0.0f, 0.0f);
						i32 editorResizeCorner = -1;
						f32Point editorResizeAnchorWorld(0.0f, 0.0f);
						bool editorEditMode = true;
						EditorState editorState;
						editorState.worldGeneration = world.getGeneration();

						while (running)
						{
							auto now = std::chrono::high_resolution_clock::now();
							f32 dt = std::chrono::duration<f32>(now - lastTime).count();
							lastTime = now;
							dt = std::min(dt, 0.1f);

							SDL_WindowID gameWinId = SDL_GetWindowID(window);
							SDL_WindowID editorWinId = editorWin.pWindow ? SDL_GetWindowID(editorWin.pWindow) : 0;

							SDL_Event event;
							while (SDL_PollEvent(&event))
							{
								SDL_WindowID targetWinId = getEventWindowID(event);
								bool isEditorEvent = editorWin.poppedOut && editorWinId != 0 && targetWinId == editorWinId;

								if (isEditorEvent && editorWin.pContext)
								{
									ImGui::SetCurrentContext(editorWin.pContext);
									SDL_Event imguiEvent = event;
									SDL_ConvertEventToRenderCoordinates(editorWin.pRenderer, &imguiEvent);
									ImGui_ImplSDL3_ProcessEvent(&imguiEvent);
									ImGui::SetCurrentContext(gameContext);
								}
								else
								{
									ImGui::SetCurrentContext(gameContext);
									SDL_Event imguiEvent = event;
									SDL_ConvertEventToRenderCoordinates(renderer, &imguiEvent);
									ImGui_ImplSDL3_ProcessEvent(&imguiEvent);
								}

								if (event.type == SDL_EVENT_QUIT)
									running = false;
								else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
								{
									if (isEditorEvent)
										debugVisible = false;
									else if (event.window.windowID == gameWinId)
										running = false;
								}
								else if (event.type == SDL_EVENT_KEY_DOWN)
								{
									if (event.key.key == SDLK_GRAVE && !event.key.repeat)
									{
										debugVisible = !debugVisible;
										if (debugVisible && editorWin.preferPoppedOut && !editorWin.poppedOut)
											editorWin.open();
									}
								}
								else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_RESIZED)
								{
									if (isEditorEvent)
									{
										ImGui::SetCurrentContext(editorWin.pContext);
										applyImGuiDpiScale(resolveDpiScale(editorWin.pWindow, editorWin.pRenderer), editorWin.appliedDpiScale);
										ImGui::SetCurrentContext(gameContext);
									}
									else if (event.window.windowID == gameWinId)
									{
										i32 w, h;
										SDL_GetWindowSize(window, &w, &h);
										world.getCamera().setViewportSize(f32Size((f32)w, (f32)h));
										if (editorState.worldOverview)
											world.getCamera().instantFrame(world.computeWorldBounds());
										else if (world.getCurrentLocation())
											world.getCamera().instantFrame(world.getCurrentLocation()->getBounds());

										i32 renderWidth = w, renderHeight = h;
										SDL_GetCurrentRenderOutputSize(renderer, &renderWidth, &renderHeight);
										world.getCamera().setPhysicalViewportSize(f32Size((f32)renderWidth, (f32)renderHeight));
										ImGui::SetCurrentContext(gameContext);
										applyImGuiDpiScale(resolveDpiScale(window, renderer), gameDpiScale);
									}
								}

								if (!isEditorEvent && !io.WantCaptureMouse && event.type == SDL_EVENT_FINGER_DOWN)
								{
									i32 viewWidth, viewHeight;
									SDL_GetWindowSize(window, &viewWidth, &viewHeight);
									f32Point pt{ event.tfinger.x * viewWidth, event.tfinger.y * viewHeight };
									if (debugVisible && editorEditMode)
									{
										std::string hitPodName;
										i32 hitPodSlot = -1;
										bool hitPod = (world.pickPodGlyphAtPoint(pt) != nullptr);
										if (hitPod && editorState.canEditPod(hitPodName))
										{
											if (!editorState.editFocusLocked)
												editorState.lockEditFocusToPod(hitPodName);
											observer_ptr<Pod> pHitPod = world.findPod(hitPodName);
											observer_ptr<Glyph> podGlyph = (pHitPod && hitPodSlot >= 0 && hitPodSlot < (i32)pHitPod->glyphs.size() && pHitPod->glyphs[(uindex)hitPodSlot] && !pHitPod->glyphs[(uindex)hitPodSlot]->getChildren().empty()) ? pHitPod->glyphs[(uindex)hitPodSlot]->getChildren().back().get() : nullptr;
											editorState.selectedGlyph = podGlyph;
											editorState.selectedLocation = nullptr;
										}
										else if (editorState.canEditWorld())
										{
											if (!editorState.editFocusLocked)
												editorState.lockEditFocusToWorld();
											editorState.selectedGlyph = world.pickGlyphAtPoint(pt);
										}
									}
									else
										world.handleMouseDown(pt);
								}
								else if (!isEditorEvent && !io.WantCaptureMouse && (!debugVisible || !editorEditMode) && event.type == SDL_EVENT_FINGER_UP)
								{
									i32 viewWidth, viewHeight;
									SDL_GetWindowSize(window, &viewWidth, &viewHeight);
									u64 currentMs = SDL_GetTicks();
									i32 taps = 1;
									if (currentMs - lastClickTime <= doubleClickThresholdMs)
									{
										taps = 2;
										lastClickTime = 0;
									}
									else
										lastClickTime = currentMs;
									world.handleMouseUp({ event.tfinger.x * viewWidth, event.tfinger.y * viewHeight }, taps);
								}
							}

							// Fallback: Poll mouse button state directly in case events aren't being generated
							float currMouseX, currMouseY;
							SDL_MouseButtonFlags currMouseState = SDL_GetMouseState(&currMouseX, &currMouseY);

							SDL_MouseButtonFlags leftButtonPressed = currMouseState & SDL_BUTTON_LMASK;
							SDL_MouseButtonFlags leftButtonWasPressed = prevMouseState & SDL_BUTTON_LMASK;
							bool gameWindowHovered = (SDL_GetMouseFocus() == window);

							if (gameWindowHovered && !io.WantCaptureMouse)
							{
								if (debugVisible && editorEditMode && editorState.worldOverview && editorState.canEditWorld())
								{
									if (leftButtonPressed && !leftButtonWasPressed)
									{
										editorResizeCorner = -1;
										if (editorState.selectedLocation)
											editorResizeCorner = hitTestResizeCorner(world.getCamera(), editorState.selectedLocation->getBounds(), { currMouseX, currMouseY }, editorResizeAnchorWorld);

										if (editorResizeCorner < 0)
										{
											f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
											observer_ptr<Location> hitLoc = nullptr;
											const auto& locs = world.getLocations();
											for (usize i = locs.size(); i > 0 && !hitLoc; --i)
											{
												if (locs[i - 1] && locs[i - 1]->getBounds().contains(worldPt))
												{
													hitLoc = locs[i - 1].get();
												}
											}
											editorState.selectedLocation = hitLoc;
											if (hitLoc)
											{
												world.currentLocation = hitLoc;
												u64 currentMs = SDL_GetTicks();
												bool isDoubleClick = (currentMs - lastClickTime <= doubleClickThresholdMs);
												if (isDoubleClick)
												{
													lastClickTime = 0;
													editorState.worldOverview = false;
													editorState.selectedLocation = nullptr;
													world.getCamera().frameRect(hitLoc->getBounds(), 0.25f, "cubicOut");
													editorDragging = false;
												}
												else
												{
													lastClickTime = currentMs;
													editorDragOffset = hitLoc->getOrigin() - worldPt;
													editorDragging = true;
												}
											}
										}
									}
									else if (leftButtonPressed && editorResizeCorner >= 0 && editorState.selectedLocation)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										bool shiftHeld = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
										f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, worldPt, shiftHeld, 80.0f);
										editorState.selectedLocation->setBounds(resized);
									}
									else if (leftButtonPressed && editorDragging && editorState.selectedLocation)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										f32Point newOrigin = worldPt + editorDragOffset;
										f32Rectangle b = editorState.selectedLocation->getBounds();
										b.x = newOrigin.x;
										b.y = newOrigin.y;
										editorState.selectedLocation->setBounds(b);
									}
									else if (!leftButtonPressed)
									{
										editorDragging = false;
										editorResizeCorner = -1;
									}
								}
								else if (debugVisible && editorEditMode)
								{
									if (leftButtonPressed && !leftButtonWasPressed)
									{
										editorResizeCorner = -1;
										if (editorState.selectedGlyph)
											editorResizeCorner = hitTestResizeCorner(world.getCamera(), editorState.selectedGlyph->getBounds(), { currMouseX, currMouseY }, editorResizeAnchorWorld);

										if (editorResizeCorner < 0)
										{
											std::string hitPodName;
											i32 hitPodSlot = -1;
											bool hitPod = (world.pickPodGlyphAtPoint({ currMouseX, currMouseY }) != nullptr);
											if (hitPod && editorState.canEditPod(hitPodName))
											{
												if (!editorState.editFocusLocked)
													editorState.lockEditFocusToPod(hitPodName);
												observer_ptr<Glyph> podGlyph = nullptr;
												editorState.selectedGlyph = podGlyph;
												editorState.selectedLocation = nullptr;
												editorDragging = true;
												editorDragOffset = f32Point(0.0f, 0.0f);
											}
											else if (editorState.canEditWorld())
											{
												if (!editorState.editFocusLocked)
													editorState.lockEditFocusToWorld();
												editorState.selectedGlyph = world.pickGlyphAtPoint({ currMouseX, currMouseY });
												if (editorState.selectedGlyph)
												{
													editorDragOffset = f32Point(0.0f, 0.0f);
													editorDragging = true;
												}
											}
										}
									}
									else if (leftButtonPressed && editorResizeCorner >= 0 && editorState.selectedGlyph)
									{
										bool shiftHeld = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, worldPt, shiftHeld, 8.0f);
										editorState.selectedGlyph->setSize(resized.w, resized.h);
										editorState.selectedGlyph->setWorldPos(resized.center());
									}
									else if (leftButtonPressed && editorDragging && editorState.selectedGlyph)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										editorState.selectedGlyph->setWorldPos(worldPt + editorDragOffset);
									}
									else if (!leftButtonPressed)
									{
										editorDragging = false;
										editorResizeCorner = -1;
									}
								}
								else
								{
									editorDragging = false;
									editorResizeCorner = -1;
									if (currMouseX != prevMouseX || currMouseY != prevMouseY)
										world.handleMouseMove({ currMouseX, currMouseY });

									if (leftButtonPressed && !leftButtonWasPressed)
										world.handleMouseDown({ currMouseX, currMouseY });
									else if (!leftButtonPressed && leftButtonWasPressed)
									{
										u64 currentMs = SDL_GetTicks();
										i32 taps = 1;
										if (currentMs - lastClickTime <= doubleClickThresholdMs)
										{
											taps = 2;
											lastClickTime = 0;
										}
										else
											lastClickTime = currentMs;
										world.handleMouseUp({ currMouseX, currMouseY }, taps);
									}
								}
							}

							prevMouseState = currMouseState;
							prevMouseX = currMouseX;
							prevMouseY = currMouseY;

							AnimationManager::instance().update(dt);
							world.update(dt);

							if (!world.pendingWorldLoad.empty())
							{
								std::string nextMapName = world.pendingWorldLoad;
								world.pendingWorldLoad.clear();
								world.switchGame(nextMapName);
								SDL_SetWindowTitle(window, buildWindowTitle(world).c_str());
							}

							if (editorState.worldGeneration != world.getGeneration())
							{
								editorState.clearSelection();
								editorState.clearEditFocus();
								editorState.worldOverview = false;
								editorState.worldGeneration = world.getGeneration();
							}

							std::string currentWindowTitle = buildWindowTitle(world, editorState.worldOverview);
							if (currentWindowTitle != lastWindowTitle)
							{
								lastWindowTitle = currentWindowTitle;
								SDL_SetWindowTitle(window, lastWindowTitle.c_str());
							}

							world.render(renderer, &editorState);
							if (debugVisible)
								world.renderEditFocusMask(renderer, editorEditMode, editorState);

							ImGui::SetCurrentContext(gameContext);
							ImGui_ImplSDLRenderer3_NewFrame();
							ImGui_ImplSDL3_NewFrame();
							i32 imguiRenderW = 0;
							i32 imguiRenderH = 0;
							SDL_GetCurrentRenderOutputSize(renderer, &imguiRenderW, &imguiRenderH);
							io.DisplaySize = ImVec2((f32)imguiRenderW, (f32)imguiRenderH);
							io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
							ImGui::NewFrame();
							if (debugVisible && !editorWin.poppedOut)
								renderDebugWindow(world, editorState, debugVisible, editorWin, editorEditMode);

							ImGui::Render();
							ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
							SDL_RenderPresent(renderer);

							if (debugVisible && editorWin.poppedOut && editorWin.pContext && editorWin.pRenderer)
							{
								ImGui::SetCurrentContext(editorWin.pContext);
								ImGui_ImplSDLRenderer3_NewFrame();
								ImGui_ImplSDL3_NewFrame();
								ImGuiIO& editorIo = ImGui::GetIO();
								i32 edW = 0;
								i32 edH = 0;
								SDL_GetCurrentRenderOutputSize(editorWin.pRenderer, &edW, &edH);
								editorIo.DisplaySize = ImVec2((f32)edW, (f32)edH);
								editorIo.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
								ImGui::NewFrame();
								renderDebugWindow(world, editorState, debugVisible, editorWin, editorEditMode);
								ImGui::Render();
								SDL_SetRenderDrawColor(editorWin.pRenderer, 24, 24, 28, 255);
								SDL_RenderClear(editorWin.pRenderer);
								ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), editorWin.pRenderer);
								SDL_RenderPresent(editorWin.pRenderer);
								ImGui::SetCurrentContext(gameContext);
							}

							if (editorWin.toggleRequested)
							{
								editorWin.toggleRequested = false;
								if (editorWin.poppedOut)
								{
									editorWin.preferPoppedOut = false;
									editorWin.close();
								}
								else
								{
									editorWin.preferPoppedOut = true;
									editorWin.open();
								}
								saveEditorPopOutPref(editorWin.preferPoppedOut);
							}

							if (!debugVisible)
							{
								editorState.selectedGlyph = nullptr;
								editorState.selectedLocation = nullptr;
								if (editorState.worldOverview)
								{
									editorState.worldOverview = false;
									if (world.getCurrentLocation())
										world.getCamera().frameRect(world.getCurrentLocation()->getBounds(), 0.25f, "cubicOut");
								}
								if (editorWin.poppedOut)
									editorWin.close();
							}
						}

						retVal = 0;
					}
				}

				AudioEngine::instance().shutdown();
				GlyphCache::instance().shutdown();
				FontEngine::instance().shutdown();

				editorWin.close();
				ImGui::SetCurrentContext(gameContext);
				ImGui_ImplSDLRenderer3_Shutdown();
				ImGui_ImplSDL3_Shutdown();
				ImGui::DestroyContext();

				SDL_DestroyRenderer(renderer);
			}

			SDL_DestroyWindow(window);
		}

		SDL_Quit();
	}

	return retVal;
}
