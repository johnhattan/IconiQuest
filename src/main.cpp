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

	std::filesystem::path resolveMapPath(const std::filesystem::path& rAssetsRoot, const std::string& rGameName)
	{
		return (rGameName.empty() || rGameName == "_default") ?
		           (rAssetsRoot / "_default" / "_map.xml") :
		           (rAssetsRoot / rGameName / "_map.xml");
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
		{
			i32 windowWidth = 800;
			i32 windowHeight = 600;
			const std::filesystem::path assetsRoot = resolveAssetsRoot();

			SdlWindowPtr window(SDL_CreateWindow(
			    "IconiQuest Engine (SDL3 + ImGui)",
			    windowWidth,
			    windowHeight,
			    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));

			if (!window)
			{
				std::cerr << "Failed to create SDL3 window: " << SDL_GetError() << std::endl;
				retVal = 1;
			}
			else
			{
				SDL_RaiseWindow(window.get());
				SDL_SetWindowMouseGrab(window.get(), false);

				SdlRendererPtr renderer(SDL_CreateRenderer(window.get(), nullptr));
				if (!renderer)
				{
					std::cerr << "Failed to create SDL3 renderer: " << SDL_GetError() << std::endl;
					retVal = 1;
				}
				else
				{
					SDL_SetRenderVSync(renderer.get(), 1);

					IMGUI_CHECKVERSION();
					ImGui::CreateContext();
					ImGuiIO& io = ImGui::GetIO();
					io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
					ImGui::StyleColorsDark();
					loadEditorFonts(assetsRoot);

					ImGuiStyle& style = ImGui::GetStyle();
					style.WindowRounding = 6.0f;
					style.FrameRounding = 4.0f;
					style.PopupRounding = 4.0f;

					ImGui_ImplSDL3_InitForSDLRenderer(window.get(), renderer.get());
					ImGui_ImplSDLRenderer3_Init(renderer.get());
					ImGuiContext* gameContext = ImGui::GetCurrentContext();
					f32 gameDpiScale = 1.0f;
					applyImGuiDpiScale(resolveDpiScale(window.get(), renderer.get()), gameDpiScale);
					EditorWindowState editorWin;
					editorWin.assetsRoot = assetsRoot;
					EditorPrefs startupEditorPrefs = loadEditorPrefs();
					editorWin.preferPoppedOut = startupEditorPrefs.poppedOut;
					editorWin.popoutWinX = startupEditorPrefs.popoutWinX;
					editorWin.popoutWinY = startupEditorPrefs.popoutWinY;
					editorWin.popoutWinW = startupEditorPrefs.popoutWinW;
					editorWin.popoutWinH = startupEditorPrefs.popoutWinH;

					std::string currentGame = "_default";
					bool headlessTest = false;
					bool validateMapsOnly = false;
					bool debugVisible = false;
					for (i32 i = 1; i < argc; ++i)
					{
						std::string_view arg = argv[i];
						if (arg == "--mansion")
							currentGame = "mansion";
						else if (arg == "--dino")
							currentGame = "dino";
						else if (arg == "--debug")
							debugVisible = true;
						else if (arg == "--test")
						{
							headlessTest = true;
							currentGame = "mansion";
						}
						else if (arg == "--validate-maps")
						{
							validateMapsOnly = true;
						}
					}

					std::string defaultFontPath = (assetsRoot / "_default" / "fonts" / "SourceSansPro-Black.ttf").string();

					GlyphCache::instance().init(renderer.get(), (assetsRoot / "_default" / "images").string());
					GlyphCache::instance().setGameAssetsRoot(assetsRoot.string());
					GlyphCache::instance().setCurrentGame(currentGame);
					Audio::instance().init((assetsRoot / "_default" / "sounds").string());
					Audio::instance().setGameAssetsRoot(assetsRoot.string());
					Audio::instance().setCurrentGame(currentGame);
					FontEngine::instance().init(defaultFontPath, 16);

					World world;

					// Keep viewport at logical size for game logic and input
					world.getCamera().setViewportSize(f32Size((f32)windowWidth, (f32)windowHeight));

					// But track the physical size for rendering operations
					i32 renderWidth = windowWidth, renderHeight = windowHeight;
					SDL_GetCurrentRenderOutputSize(renderer.get(), &renderWidth, &renderHeight);
					world.getCamera().setPhysicalViewportSize(f32Size((f32)renderWidth, (f32)renderHeight));

					world.setGameAssetsRoot(assetsRoot.string());
					world.setCurrentGame(currentGame);

					if (validateMapsOnly)
					{
						retVal = validateAllMaps(assetsRoot);
					}
					else
					{
						std::string mapPath = resolveMapPath(assetsRoot, currentGame).string();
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
								retVal = runHeadlessTests(world, assetsRoot);
							}
							else
					{
						bool running = true;
						if (debugVisible && editorWin.preferPoppedOut && !editorWin.poppedOut)
							editorWin.open();
						std::string lastWindowTitle = buildWindowTitle(world);
						SDL_SetWindowTitle(window.get(), lastWindowTitle.c_str());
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

							SDL_WindowID gameWinId = SDL_GetWindowID(window.get());
							SDL_WindowID editorWinId = editorWin.pWindow ? SDL_GetWindowID(editorWin.pWindow.get()) : 0;

							SDL_Event event;
							while (SDL_PollEvent(&event))
							{
								SDL_WindowID targetWinId = getEventWindowID(event);
								bool isEditorEvent = editorWin.poppedOut && editorWinId != 0 && targetWinId == editorWinId;

								if (isEditorEvent && editorWin.pContext)
								{
									ImGui::SetCurrentContext(editorWin.pContext);
									SDL_Event imguiEvent = event;
									SDL_ConvertEventToRenderCoordinates(editorWin.pRenderer.get(), &imguiEvent);
									ImGui_ImplSDL3_ProcessEvent(&imguiEvent);
									ImGui::SetCurrentContext(gameContext);
								}
								else
								{
									ImGui::SetCurrentContext(gameContext);
									SDL_Event imguiEvent = event;
									SDL_ConvertEventToRenderCoordinates(renderer.get(), &imguiEvent);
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
										applyImGuiDpiScale(resolveDpiScale(editorWin.pWindow.get(), editorWin.pRenderer.get()), editorWin.appliedDpiScale);
										ImGui::SetCurrentContext(gameContext);
									}
									else if (event.window.windowID == gameWinId)
									{
										i32 w, h;
										SDL_GetWindowSize(window.get(), &w, &h);
										world.getCamera().setViewportSize(f32Size((f32)w, (f32)h));
										if (editorState.worldOverview)
											world.getCamera().instantFrame(world.computeWorldBounds());
										else if (world.getCurrentLocation())
											world.getCamera().instantFrame(world.getCurrentLocation()->getBounds());

										i32 renderWidth = w, renderHeight = h;
										SDL_GetCurrentRenderOutputSize(renderer.get(), &renderWidth, &renderHeight);
										world.getCamera().setPhysicalViewportSize(f32Size((f32)renderWidth, (f32)renderHeight));
										ImGui::SetCurrentContext(gameContext);
										applyImGuiDpiScale(resolveDpiScale(window.get(), renderer.get()), gameDpiScale);
									}
								}

								if (!isEditorEvent && !io.WantCaptureMouse && event.type == SDL_EVENT_FINGER_DOWN)
								{
									i32 viewWidth, viewHeight;
									SDL_GetWindowSize(window.get(), &viewWidth, &viewHeight);
									f32Point pt{ event.tfinger.x * viewWidth, event.tfinger.y * viewHeight };
									if (debugVisible && editorEditMode)
									{
										observer_ptr<Glyph> pHitPodGlyph = world.pickPodGlyphAtPoint(pt);
										if (pHitPodGlyph && editorState.canEditPod(""))
										{
											if (!editorState.editFocusLocked)
												editorState.lockEditFocusToPod("");
											editorState.selectedGlyph = pHitPodGlyph;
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
									SDL_GetWindowSize(window.get(), &viewWidth, &viewHeight);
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
							bool gameWindowHovered = (SDL_GetMouseFocus() == window.get());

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
											observer_ptr<Glyph> pHitPodGlyph = world.pickPodGlyphAtPoint({ currMouseX, currMouseY });
											if (pHitPodGlyph && editorState.canEditPod(""))
											{
												if (!editorState.editFocusLocked)
													editorState.lockEditFocusToPod("");
												editorState.selectedGlyph = pHitPodGlyph;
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
								std::string nextMapName = std::move(world.pendingWorldLoad);
								world.pendingWorldLoad.clear();
								world.switchGame(nextMapName);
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
								lastWindowTitle = std::move(currentWindowTitle);
								SDL_SetWindowTitle(window.get(), lastWindowTitle.c_str());
							}

							world.render(renderer.get(), &editorState);
							if (debugVisible)
								world.renderEditFocusMask(renderer.get(), editorEditMode, editorState);

							ImGui::SetCurrentContext(gameContext);
							ImGui_ImplSDLRenderer3_NewFrame();
							ImGui_ImplSDL3_NewFrame();
							i32 imguiRenderW = 0;
							i32 imguiRenderH = 0;
							SDL_GetCurrentRenderOutputSize(renderer.get(), &imguiRenderW, &imguiRenderH);
							io.DisplaySize = ImVec2((f32)imguiRenderW, (f32)imguiRenderH);
							io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
							ImGui::NewFrame();
							if (debugVisible && !editorWin.poppedOut)
								renderDebugWindow(world, editorState, debugVisible, editorWin, editorEditMode);

							ImGui::Render();
							ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
							SDL_RenderPresent(renderer.get());

							if (debugVisible && editorWin.poppedOut && editorWin.pContext && editorWin.pRenderer)
							{
								ImGui::SetCurrentContext(editorWin.pContext);
								ImGui_ImplSDLRenderer3_NewFrame();
								ImGui_ImplSDL3_NewFrame();
								ImGuiIO& editorIo = ImGui::GetIO();
								i32 edW = 0;
								i32 edH = 0;
								SDL_GetCurrentRenderOutputSize(editorWin.pRenderer.get(), &edW, &edH);
								editorIo.DisplaySize = ImVec2((f32)edW, (f32)edH);
								editorIo.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
								ImGui::NewFrame();
								renderDebugWindow(world, editorState, debugVisible, editorWin, editorEditMode);
								ImGui::Render();
								SDL_SetRenderDrawColor(editorWin.pRenderer.get(), 24, 24, 28, 255);
								SDL_RenderClear(editorWin.pRenderer.get());
								ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), editorWin.pRenderer.get());
								SDL_RenderPresent(editorWin.pRenderer.get());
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
					}

					Audio::instance().shutdown();
					GlyphCache::instance().shutdown();
					FontEngine::instance().shutdown();

					editorWin.close();
					ImGui::SetCurrentContext(gameContext);
					ImGui_ImplSDLRenderer3_Shutdown();
					ImGui_ImplSDL3_Shutdown();
					ImGui::DestroyContext();
				}
			}
		}

		SDL_Quit();
	}

	return retVal;
}
