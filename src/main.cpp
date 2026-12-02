#include "Animation.hpp"
#include "AudioEngine.hpp"
#include "FontEngine.hpp"
#include "GlyphCache.hpp"
#include "World.hpp"
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "pch.hpp"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

namespace
{
	constexpr u32 EditorIconWorld = 0xF0AC;
	constexpr u32 EditorIconLocation = 0xF3C5;
	constexpr u32 EditorIconActor = 0xF1B2;
	constexpr u32 EditorIconInventory = 0xF5D4;

	std::string editorIcon(u32 codepoint)
	{
		std::string retVal;
		if (codepoint <= 0x7F)
			retVal += static_cast<char>(codepoint);
		else if (codepoint <= 0x7FF)
		{
			retVal += static_cast<char>(0xC0 | (codepoint >> 6));
			retVal += static_cast<char>(0x80 | (codepoint & 0x3F));
		}
		else if (codepoint <= 0xFFFF)
		{
			retVal += static_cast<char>(0xE0 | (codepoint >> 12));
			retVal += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
			retVal += static_cast<char>(0x80 | (codepoint & 0x3F));
		}
		return retVal;
	}

	f32 resolveDpiScale(SDL_Window* pWindow, SDL_Renderer* pRenderer)
	{
		f32 retVal = 1.0f;
		if (pWindow && pRenderer)
		{
			i32 windowW = 0;
			i32 windowH = 0;
			i32 outputW = 0;
			i32 outputH = 0;
			SDL_GetWindowSize(pWindow, &windowW, &windowH);
			SDL_GetCurrentRenderOutputSize(pRenderer, &outputW, &outputH);
			if (windowW > 0 && windowH > 0)
				retVal = std::max(1.0f, std::min(((f32)outputW / (f32)windowW), ((f32)outputH / (f32)windowH)));
		}
		return retVal;
	}

	std::filesystem::path resolveAssetsRoot();

	void loadEditorFonts()
	{
		ImGuiIO& rIo = ImGui::GetIO();
		rIo.Fonts->AddFontDefaultVector();

		std::filesystem::path iconFontPath = resolveAssetsRoot() / "_default" / "fonts" / "FontAwesome-Regular.otf";

		static const ImWchar iconRanges[] = {
			static_cast<ImWchar>(EditorIconWorld), static_cast<ImWchar>(EditorIconWorld),
			static_cast<ImWchar>(EditorIconActor), static_cast<ImWchar>(EditorIconActor),
			static_cast<ImWchar>(EditorIconLocation), static_cast<ImWchar>(EditorIconLocation),
			static_cast<ImWchar>(EditorIconInventory), static_cast<ImWchar>(EditorIconInventory),
			0
		};

		ImFontConfig iconConfig;
		iconConfig.MergeMode = true;
		iconConfig.PixelSnapH = true;
		iconConfig.SizePixels = 0.0f;
		if (!rIo.Fonts->AddFontFromFileTTF(iconFontPath.string().c_str(), 0.0f, &iconConfig, iconRanges))
			std::cerr << "[Editor] Failed to load icon font: " << iconFontPath << std::endl;
	}

	void applyImGuiDpiScale(f32 dpiScale, f32& rAppliedScale)
	{
		f32 clampedScale = std::clamp(dpiScale, 1.0f, 4.0f);
		if (std::abs(clampedScale - rAppliedScale) > 0.01f)
		{
			f32 ratio = clampedScale / rAppliedScale;
			ImGui::GetStyle().ScaleAllSizes(ratio);
			ImGui::GetIO().FontGlobalScale = clampedScale;
			rAppliedScale = clampedScale;
		}
	}

	struct EditorWindowState
	{
		bool poppedOut = false;
		bool preferPoppedOut = false;
		bool toggleRequested = false;
		SDL_Window* pWindow = nullptr;
		SDL_Renderer* pRenderer = nullptr;
		ImGuiContext* pContext = nullptr;
		f32 appliedDpiScale = 1.0f;

		bool open()
		{
			if (pWindow)
				return true;
			pWindow = SDL_CreateWindow(
			    "IconiQuest Editor",
			    560,
			    720,
			    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
			if (!pWindow)
				return false;
			pRenderer = SDL_CreateRenderer(pWindow, NULL);
			if (!pRenderer)
			{
				SDL_DestroyWindow(pWindow);
				pWindow = nullptr;
				return false;
			}
			SDL_SetRenderVSync(pRenderer, 1);

			ImGuiContext* prevCtx = ImGui::GetCurrentContext();
			pContext = ImGui::CreateContext();
			ImGui::SetCurrentContext(pContext);
			ImGuiIO& editorIo = ImGui::GetIO();
			editorIo.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			ImGui::StyleColorsDark();
			loadEditorFonts();
			ImGuiStyle& style = ImGui::GetStyle();
			style.WindowRounding = 6.0f;
			style.FrameRounding = 4.0f;
			style.PopupRounding = 4.0f;

			ImGui_ImplSDL3_InitForSDLRenderer(pWindow, pRenderer);
			ImGui_ImplSDLRenderer3_Init(pRenderer);
			appliedDpiScale = 1.0f;
			applyImGuiDpiScale(resolveDpiScale(pWindow, pRenderer), appliedDpiScale);
			ImGui::SetCurrentContext(prevCtx);
			poppedOut = true;
			return true;
		}

		void close()
		{
			if (pContext)
			{
				ImGuiContext* prevCtx = ImGui::GetCurrentContext();
				ImGui::SetCurrentContext(pContext);
				ImGui_ImplSDLRenderer3_Shutdown();
				ImGui_ImplSDL3_Shutdown();
				ImGui::DestroyContext(pContext);
				if (prevCtx == pContext)
					prevCtx = nullptr;
				pContext = nullptr;
				ImGui::SetCurrentContext(prevCtx);
			}
			if (pRenderer)
			{
				SDL_DestroyRenderer(pRenderer);
				pRenderer = nullptr;
			}
			if (pWindow)
			{
				SDL_DestroyWindow(pWindow);
				pWindow = nullptr;
			}
			appliedDpiScale = 1.0f;
			poppedOut = false;
		}
	};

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

	void renderPropertyTable(const char* rLabel, PropertyDictionary& rProps, bool editable = false, bool showHeader = true)
	{
		bool open = !showHeader || ImGui::CollapsingHeader(rLabel, ImGuiTreeNodeFlags_DefaultOpen);
		if (open)
		{
			if (ImGui::BeginTable(rLabel, editable ? 4 : 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0.0f, 220.0f)))
			{
				ImGui::TableSetupColumn("Property");
				ImGui::TableSetupColumn("Value");
				ImGui::TableSetupColumn("State");
				if (editable)
					ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 40.0f);
				ImGui::TableHeadersRow();

				std::string keyToRemove;
				for (const std::string& rKey : rProps.allKeys())
				{
					ImGui::PushID(rKey.c_str());
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::TextUnformatted(rKey.c_str());
					ImGui::TableSetColumnIndex(1);
					std::string value = rProps.get(rKey);
					if (editable)
					{
						char buf[256] = {};
						std::snprintf(buf, sizeof(buf), "%s", value.c_str());
						ImGui::SetNextItemWidth(-FLT_MIN);
						if (ImGui::InputText("##val", buf, sizeof(buf)))
							rProps.set(rKey, buf);
					}
					else
					{
						ImGui::TextUnformatted(value.c_str());
					}
					ImGui::TableSetColumnIndex(2);
					bool hasDelta = rProps.getDeltas().find(rKey) != rProps.getDeltas().end();
					ImGui::TextUnformatted(hasDelta ? "modified" : "original");
					if (editable)
					{
						ImGui::TableSetColumnIndex(3);
						if (ImGui::SmallButton("X"))
							keyToRemove = rKey;
					}
					ImGui::PopID();
				}

				if (!keyToRemove.empty())
					rProps.remove(keyToRemove);

				ImGui::EndTable();
			}

			if (editable)
			{
				static char newKey[128] = "";
				static char newVal[256] = "";
				ImGui::PushID(rLabel);
				ImGui::SetNextItemWidth(140.0f);
				ImGui::InputTextWithHint("##newKey", "Property", newKey, sizeof(newKey));
				ImGui::SameLine();
				ImGui::SetNextItemWidth(180.0f);
				ImGui::InputTextWithHint("##newVal", "Value", newVal, sizeof(newVal));
				ImGui::SameLine();
				if (ImGui::Button("Add") && newKey[0] != '\0')
				{
					rProps.set(newKey, newVal);
					newKey[0] = '\0';
					newVal[0] = '\0';
				}
				ImGui::PopID();
			}
		}
	}

	struct PendingReparent
	{
		observer_ptr<Actor> child = nullptr;
		observer_ptr<Actor> newParent = nullptr;
		bool active = false;
	};

	void renderActorNode(observer_ptr<Actor> pActor, observer_ptr<Actor>& rSelectedActor, PendingReparent& rPendingReparent)
	{
		if (pActor)
		{
			std::string label = editorIcon(EditorIconActor) + " " + pActor->getName();
			if (pActor->isHidden())
				label += " [hidden]";

			ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
			if (pActor->getChildren().empty())
				flags |= ImGuiTreeNodeFlags_Leaf;
			if (rSelectedActor == pActor)
				flags |= ImGuiTreeNodeFlags_Selected;

			bool open = ImGui::TreeNodeEx(pActor.get(), flags, "%s", label.c_str());
			if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
				rSelectedActor = pActor;

			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				Actor* rawPtr = pActor.get();
				ImGui::SetDragDropPayload("IQ_ACTOR_PTR", &rawPtr, sizeof(Actor*));
				ImGui::Text("Move %s", pActor->getName().c_str());
				ImGui::EndDragDropSource();
			}

			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_ACTOR_PTR"))
				{
					Actor* dropped = *static_cast<Actor* const*>(payload->Data);
					if (dropped && dropped != pActor.get())
					{
						rPendingReparent.child = dropped;
						rPendingReparent.newParent = pActor;
						rPendingReparent.active = true;
					}
				}
				ImGui::EndDragDropTarget();
			}

			if (open)
			{
				for (const auto& pChild : pActor->getChildren())
					renderActorNode(observer_ptr<Actor>(pChild.get()), rSelectedActor, rPendingReparent);

				ImGui::TreePop();
			}
		}
	}

	std::string generateUniqueActorName(const Location& rLocation, const std::string& rBase = "actor")
	{
		for (i32 i = 1; i < 10000; ++i)
		{
			std::string candidate = rBase + "_" + std::to_string(i);
			if (!rLocation.findActor(candidate))
				return candidate;
		}
		return rBase + "_new";
	}

	std::string generateUniqueLocationName(const World& rWorld, const std::string& rBase = "location")
	{
		for (i32 i = 1; i < 10000; ++i)
		{
			std::string candidate = rBase + "_" + std::to_string(i);
			if (!rWorld.findLocation(candidate))
				return candidate;
		}
		return rBase + "_new";
	}

	i32 hitTestResizeCorner(const Camera& rCamera, const f32Rectangle& rWorldBounds, const f32Point& rMousePt, f32Point& rOutAnchorWorld)
	{
		f32Rectangle screenBounds = rCamera.worldToScreenRect(rWorldBounds);
		f32Point screenCorners[4] = {
			{ screenBounds.x, screenBounds.y },
			{ screenBounds.x + screenBounds.w, screenBounds.y },
			{ screenBounds.x, screenBounds.y + screenBounds.h },
			{ screenBounds.x + screenBounds.w, screenBounds.y + screenBounds.h }
		};
		f32Point oppositeWorld[4] = {
			{ rWorldBounds.x + rWorldBounds.w, rWorldBounds.y + rWorldBounds.h },
			{ rWorldBounds.x, rWorldBounds.y + rWorldBounds.h },
			{ rWorldBounds.x + rWorldBounds.w, rWorldBounds.y },
			{ rWorldBounds.x, rWorldBounds.y }
		};
		for (i32 c = 0; c < 4; ++c)
		{
			if (screenCorners[c].distance(rMousePt) <= 10.0f)
			{
				rOutAnchorWorld = oppositeWorld[c];
				return c;
			}
		}
		return -1;
	}

	f32Rectangle computeResizedBounds(const f32Point& rAnchorWorld, const f32Point& rMouseWorld, bool squareLock, f32 minSize)
	{
		f32 dx = rMouseWorld.x - rAnchorWorld.x;
		f32 dy = rMouseWorld.y - rAnchorWorld.y;
		f32 newW = std::max(minSize, std::abs(dx));
		f32 newH = std::max(minSize, std::abs(dy));
		if (squareLock)
		{
			f32 side = std::max(newW, newH);
			newW = side;
			newH = side;
		}
		f32 dirX = (dx >= 0.0f) ? 1.0f : -1.0f;
		f32 dirY = (dy >= 0.0f) ? 1.0f : -1.0f;
		f32 x1 = rAnchorWorld.x;
		f32 y1 = rAnchorWorld.y;
		f32 x2 = rAnchorWorld.x + dirX * newW;
		f32 y2 = rAnchorWorld.y + dirY * newH;
		return f32Rectangle(std::min(x1, x2), std::min(y1, y2), newW, newH);
	}

	std::filesystem::path getEditorPrefsPath()
	{
		std::filesystem::path retVal;
		char* prefPath = SDL_GetPrefPath("IconiQuest", "IconiQuest");
		if (prefPath)
		{
			retVal = std::filesystem::path(prefPath) / "editor_prefs.cfg";
			SDL_free(prefPath);
		}
		return retVal;
	}

	bool loadEditorPopOutPref()
	{
		bool poppedOut = false;
		std::filesystem::path prefsPath = getEditorPrefsPath();
		if (!prefsPath.empty())
		{
			std::ifstream in(prefsPath);
			std::string line;
			while (std::getline(in, line))
			{
				if (line.rfind("poppedOut=", 0) == 0)
					poppedOut = (line.substr(10) == "1" || line.substr(10) == "true");
			}
		}
		return poppedOut;
	}

	void saveEditorPopOutPref(bool poppedOut)
	{
		std::filesystem::path prefsPath = getEditorPrefsPath();
		if (!prefsPath.empty())
		{
			std::ofstream out(prefsPath, std::ios::trunc);
			if (out.is_open())
				out << "poppedOut=" << (poppedOut ? "1" : "0") << "\n";
		}
	}

	std::string capitalizeFirst(std::string value)
	{
		if (!value.empty())
			value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
		return value;
	}

	std::string buildWindowTitle(const World& rWorld)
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
		if (showLocation && pLoc && !rWorld.worldOverview)
		{
			std::string locName = pLoc->props.get("title");
			if (locName.empty())
				locName = capitalizeFirst(pLoc->getName());
			if (!locName.empty())
				title += " - " + locName;
		}
		return title;
	}

	void renderDebugWindow(World& rWorld, bool& rVisible, EditorWindowState& rEditorWin)
	{
		observer_ptr<Actor>& selectedActor = rWorld.selectedActor;

		ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None;
		if (rEditorWin.poppedOut)
		{
			ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
			ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize, ImGuiCond_Always);
			windowFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;
		}
		else
		{
			ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowSize(ImVec2(520.0f, 560.0f), ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowCollapsed(false, ImGuiCond_FirstUseEver);
		}

		if (ImGui::Begin("Editor / Debug", &rVisible, windowFlags))
		{
			if (ImGui::Button(rEditorWin.poppedOut ? "Dock In Game" : "Pop Out Window"))
				rEditorWin.toggleRequested = true;
			ImGui::SameLine();
			observer_ptr<Location> pLocation = rWorld.getCurrentLocation();
			if (pLocation)
				ImGui::Text("Current Location: %s", pLocation->getName().c_str());
			else
				ImGui::TextUnformatted("Current Location: none");
			ImGui::SameLine();
			if (ImGui::Button(rWorld.worldOverview ? "Back to Location" : "World Overview"))
			{
				rWorld.worldOverview = !rWorld.worldOverview;
				if (rWorld.worldOverview)
				{
					rWorld.selectedActor = nullptr;
					rWorld.selectedLocation = pLocation;
					rWorld.getCamera().frameRect(rWorld.computeWorldBounds(), 0.25f, "cubicOut");
				}
				else
				{
					rWorld.selectedLocation = nullptr;
					if (pLocation)
						rWorld.getCamera().frameRect(pLocation->getBounds(), 0.25f, "cubicOut");
				}
			}

			std::string worldHeader = editorIcon(EditorIconWorld) + "  World";
			if (ImGui::CollapsingHeader(worldHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				renderPropertyTable("World Properties", rWorld.props, true, false);

				static char newLocName[128] = "";
				ImGui::SetNextItemWidth(180.0f);
				ImGui::InputTextWithHint("##newLocName", "New location name", newLocName, sizeof(newLocName));
				ImGui::SameLine();
				if (ImGui::Button("+ Add Location"))
				{
					std::string locName = newLocName[0] != '\0' ? std::string(newLocName) : generateUniqueLocationName(rWorld);
					if (!rWorld.findLocation(locName))
					{
						f32 nextX = (f32)rWorld.getLocations().size() * 900.0f;
						auto pNewLoc = std::make_unique<Location>(locName, &rWorld);
						pNewLoc->props.setOrg("x", std::to_string(nextX));
						pNewLoc->props.setOrg("y", "0");
						pNewLoc->setBounds(f32Rectangle(nextX, 0.0f, 800.0f, 600.0f));
						rWorld.addLocation(std::move(pNewLoc));
						selectedActor = nullptr;
						if (rWorld.worldOverview)
						{
							rWorld.selectedLocation = rWorld.findLocation(locName);
							rWorld.getCamera().frameRect(rWorld.computeWorldBounds(), 0.25f, "cubicOut");
						}
						else
						{
							rWorld.changeLocation(locName, 0.25f, "cubicOut");
							pLocation = rWorld.getCurrentLocation();
						}
						newLocName[0] = '\0';
					}
				}

				PendingReparent pendingReparent;
				observer_ptr<Location> pendingReparentLoc = nullptr;
				observer_ptr<Actor> pendingMoveActor = nullptr;
				observer_ptr<Location> pendingMoveTargetLoc = nullptr;

				for (const auto& pLoc : rWorld.getLocations())
				{
					if (!pLoc)
						continue;

					bool isCurrent = (pLoc.get() == pLocation.get());
					std::string locLabel = editorIcon(EditorIconLocation) + " " + pLoc->getName() + " (" + std::to_string(pLoc->getAllActors().size()) + ")";
					if (isCurrent)
						locLabel += " [current]";

					ImGuiTreeNodeFlags locFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
					if (isCurrent)
						locFlags |= ImGuiTreeNodeFlags_Selected | ImGuiTreeNodeFlags_DefaultOpen;

					bool locOpen = ImGui::TreeNodeEx(pLoc.get(), locFlags, "%s", locLabel.c_str());
					if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen() && !isCurrent)
					{
						selectedActor = nullptr;
						rWorld.changeLocation(pLoc->getName(), 0.25f, "cubicOut");
						pLocation = rWorld.getCurrentLocation();
					}

					if (ImGui::BeginDragDropTarget())
					{
						if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_ACTOR_PTR"))
						{
							Actor* dropped = *static_cast<Actor* const*>(payload->Data);
							if (dropped)
							{
								if (dropped->getLocation() == pLoc.get())
								{
									pendingReparent.child = dropped;
									pendingReparent.newParent = nullptr;
									pendingReparent.active = true;
									pendingReparentLoc = pLoc.get();
								}
								else
								{
									pendingMoveActor = dropped;
									pendingMoveTargetLoc = pLoc.get();
								}
							}
						}
						ImGui::EndDragDropTarget();
					}

					if (locOpen)
					{
						ImGui::PushID(pLoc.get());
						static char newActorName[128] = "";
						static i32 newActorTypeIdx = 0;
						const char* actorTypes[] = { "item", "glyph" };

						f32 availW = ImGui::GetContentRegionAvail().x;
						f32 spacing = ImGui::GetStyle().ItemSpacing.x;
						f32 buttonW = ImGui::CalcTextSize("+ Add Actor").x + ImGui::GetStyle().FramePadding.x * 2.0f;
						f32 comboW = std::max(110.0f * ImGui::GetIO().FontGlobalScale, ImGui::CalcTextSize("glyph").x + ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2.0f);
						f32 nameW = std::max(140.0f * ImGui::GetIO().FontGlobalScale, availW - buttonW - comboW - spacing * 2.0f);

						ImGui::SetNextItemWidth(nameW);
						ImGui::InputTextWithHint("##newActorName", "New actor name", newActorName, sizeof(newActorName));
						ImGui::SameLine();
						ImGui::SetNextItemWidth(comboW);
						ImGui::Combo("##newActorType", &newActorTypeIdx, actorTypes, 2);
						ImGui::SameLine();
						if (ImGui::Button("+ Add Actor"))
						{
							std::string actorName = newActorName[0] != '\0' ? std::string(newActorName) : generateUniqueActorName(*pLoc);
							if (!pLoc->findActor(actorName))
							{
								bool addAsChild = (selectedActor && selectedActor->getLocation() == pLoc.get());
								f32Point localPos = addAsChild ? f32Point(40.0f, 40.0f) : f32Point(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
								auto pNewActor = std::make_unique<Actor>(actorName, pLoc.get(), localPos, f32Size(64.0f, 64.0f));
								pNewActor->props.setOrg("nodeType", actorTypes[newActorTypeIdx]);
								pNewActor->props.setOrg("glyph", "glyphMouse");
								if (newActorTypeIdx == 0)
								{
									pNewActor->props.setOrg("item", "true");
									pNewActor->props.setOrg("draggable", "true");
								}
								observer_ptr<Actor> pAdded = pNewActor.get();
								if (addAsChild)
									selectedActor->addChild(std::move(pNewActor));
								else
									pLoc->addActor(std::move(pNewActor));
								selectedActor = pAdded;
								newActorName[0] = '\0';
							}
						}

						for (const auto& pActor : pLoc->getActors())
							renderActorNode(observer_ptr<Actor>(pActor.get()), selectedActor, pendingReparent);

						if (pendingReparent.active && !pendingReparentLoc && pendingReparent.child && pendingReparent.child->getLocation() == pLoc.get())
							pendingReparentLoc = pLoc.get();

						ImGui::PopID();
						ImGui::TreePop();
					}
				}

				if (pendingReparent.active && pendingReparent.child && pendingReparentLoc)
					pendingReparentLoc->reparentActor(pendingReparent.child, pendingReparent.newParent);
				else if (pendingMoveActor && pendingMoveTargetLoc)
				{
					f32Point localOffset(pendingMoveTargetLoc->getBounds().w * 0.5f, pendingMoveTargetLoc->getBounds().h * 0.5f);
					pendingMoveTargetLoc->takeActor(pendingMoveActor);
					pendingMoveActor->setPos(localOffset);
				}
			}

			std::string inventoryHeader = editorIcon(EditorIconInventory) + "  Inventory";
			if (ImGui::CollapsingHeader(inventoryHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				PendingReparent unusedReparent;
				ImGui::Text("Inventory Open: %s", rWorld.isInventoryOpen() ? "yes" : "no");
				for (usize i = 0; i < rWorld.inventoryItems.size(); ++i)
				{
					observer_ptr<Actor> pActor = rWorld.inventoryItems[i];
					if (pActor)
					{
						std::string slotLabel = "Slot " + std::to_string(i);
						if (ImGui::TreeNode(slotLabel.c_str()))
						{
							renderActorNode(pActor, selectedActor, unusedReparent);
							ImGui::TreePop();
						}
					}
					else
					{
						ImGui::TextDisabled("Slot %zu: empty", i);
					}
				}
			}

			if (selectedActor)
			{
				ImGui::Separator();
				ImGui::Text("%s  Selected Actor: %s", editorIcon(EditorIconActor).c_str(), selectedActor->getName().c_str());
				ImGui::SameLine();
				if (ImGui::Button("Delete Actor"))
				{
					observer_ptr<Location> pActorLoc = selectedActor->getLocation();
					if (pActorLoc)
						pActorLoc->removeActor(selectedActor);
					selectedActor = nullptr;
				}
			}

			if (selectedActor)
			{
				if (pLocation && selectedActor->getLocation() == pLocation)
				{
					observer_ptr<Actor> currParent = selectedActor->getParent();
					std::string parentName = currParent ? currParent->getName() : "(Location Root)";
					if (ImGui::BeginCombo("Parent", parentName.c_str()))
					{
						if (ImGui::Selectable("(Location Root)", !currParent))
							pLocation->reparentActor(selectedActor, nullptr);

						for (observer_ptr<Actor> candidate : pLocation->getAllActors())
						{
							if (candidate && candidate != selectedActor && !candidate->isDescendantOf(selectedActor))
							{
								bool isSelected = (currParent == candidate);
								if (ImGui::Selectable(candidate->getName().c_str(), isSelected))
									pLocation->reparentActor(selectedActor, candidate);
							}
						}
						ImGui::EndCombo();
					}
				}

				if (ImGui::BeginCombo("Move to Location", selectedActor->getLocation() ? selectedActor->getLocation()->getName().c_str() : "(none)"))
				{
					for (const auto& pLoc : rWorld.getLocations())
					{
						if (!pLoc)
							continue;
						bool isCurrent = (selectedActor->getLocation() == pLoc.get());
						if (ImGui::Selectable(pLoc->getName().c_str(), isCurrent) && !isCurrent)
						{
							f32Point localOffset(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
							pLoc->takeActor(selectedActor);
							selectedActor->setPos(localOffset);
						}
					}
					ImGui::EndCombo();
				}

				f32Point pos = selectedActor->getPos();
				f32Point worldPos = selectedActor->getWorldPos();
				f32 size[2] = { selectedActor->getWidth(), selectedActor->getHeight() };
				if (ImGui::DragFloat2("Local Pos (x, y)", &pos.x, 1.0f))
					selectedActor->setPos(pos);
				ImGui::Text("World Pos: %.1f, %.1f", worldPos.x, worldPos.y);
				if (ImGui::DragFloat2("Size (w, h)", size, 1.0f, 1.0f, 4096.0f))
					selectedActor->setSize(size[0], size[1]);

				renderPropertyTable("Selected Properties", selectedActor->props, true);
			}
		}
		ImGui::End();
	}
} // namespace

i32 main(i32 argc, char* argv[])
{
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
				loadEditorFonts();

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
				editorWin.preferPoppedOut = loadEditorPopOutPref();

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
						std::cout << "  - Location '" << loc->getName() << "' with " << loc->getAllActors().size() << " actors (" << loc->getActors().size() << " root). Bounds: ["
						          << loc->getBounds().x << ", " << loc->getBounds().y << ", " << loc->getBounds().w << ", " << loc->getBounds().h << "]" << std::endl;
					}

					if (headlessTest)
					{
						observer_ptr<Location> foyer = world.findLocation("foyer");
						observer_ptr<Location> startupLocation = world.getCurrentLocation();
						if (!foyer)
						{
							std::cerr << "[Test Error] foyer location not found in mansion XML." << std::endl;
							retVal = 1;
						}
						else if (!startupLocation || startupLocation != foyer)
						{
							std::cerr << "[Test Error] Startup location should be foyer." << std::endl;
							retVal = 1;
						}
						else
						{
							observer_ptr<Actor> foyerTable = foyer->findActor("foyer_table");
							observer_ptr<Actor> foyerBook = foyer->findActor("foyer_book");
							observer_ptr<Actor> foyerWindup = foyer->findActor("foyer_windup");
							if (!foyerTable || !foyerBook || !foyerWindup)
							{
								std::cerr << "[Test Error] Missing expected mansion entities (foyer_table/book/windup)." << std::endl;
								retVal = 1;
							}
							else if (foyerBook->getParent() != foyerTable || foyerWindup->getParent() != foyerBook)
							{
								std::cerr << "[Test Error] Parent-child hierarchy mismatch for foyer_table -> foyer_book -> foyer_windup." << std::endl;
								retVal = 1;
							}
							else if (std::abs(foyerWindup->getWorldPos().x - (400.0f + 35.0f + 52.0f)) > 0.01f ||
							         std::abs(foyerWindup->getWorldPos().y - (360.0f - 95.0f + 24.0f)) > 0.01f)
							{
								std::cerr << "[Test Error] Relative-to-world position mismatch for nested foyer_windup." << std::endl;
								retVal = 1;
							}
							else if (!foyerBook->isHidden() || !foyerWindup->isHidden())
							{
								std::cerr << "[Test Error] foyer_book and foyer_windup should be hidden on startup." << std::endl;
								retVal = 1;
							}
							else
							{
								std::cout << "[IconiQuest] Headless test passed: XML startup location and nested actors are valid." << std::endl;
								retVal = 0;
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
									if (debugVisible)
										world.selectedActor = world.pickActorAtPoint(pt);
									else
										world.handleMouseDown(pt);
								}
								else if (!isEditorEvent && !io.WantCaptureMouse && !debugVisible && event.type == SDL_EVENT_FINGER_UP)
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
								if (debugVisible && world.worldOverview)
								{
									if (leftButtonPressed && !leftButtonWasPressed)
									{
										editorResizeCorner = -1;
										if (world.selectedLocation)
											editorResizeCorner = hitTestResizeCorner(world.getCamera(), world.selectedLocation->getBounds(), { currMouseX, currMouseY }, editorResizeAnchorWorld);

										if (editorResizeCorner < 0)
										{
											f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
											observer_ptr<Location> hitLoc = nullptr;
											const auto& locs = world.getLocations();
											for (usize i = locs.size(); i > 0; --i)
											{
												if (locs[i - 1] && locs[i - 1]->getBounds().contains(worldPt))
												{
													hitLoc = locs[i - 1].get();
													break;
												}
											}
											world.selectedLocation = hitLoc;
											if (hitLoc)
											{
												world.currentLocation = hitLoc;
												u64 currentMs = SDL_GetTicks();
												bool isDoubleClick = (currentMs - lastClickTime <= doubleClickThresholdMs);
												if (isDoubleClick)
												{
													lastClickTime = 0;
													world.worldOverview = false;
													world.selectedLocation = nullptr;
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
									else if (leftButtonPressed && editorResizeCorner >= 0 && world.selectedLocation)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										bool shiftHeld = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
										f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, worldPt, shiftHeld, 80.0f);
										world.selectedLocation->setBounds(resized);
										world.selectedLocation->props.setFloat("x", resized.x);
										world.selectedLocation->props.setFloat("y", resized.y);
										world.selectedLocation->props.setFloat("w", resized.w);
										world.selectedLocation->props.setFloat("h", resized.h);
									}
									else if (leftButtonPressed && editorDragging && world.selectedLocation)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										f32Point newOrigin = worldPt + editorDragOffset;
										f32Rectangle b = world.selectedLocation->getBounds();
										b.x = newOrigin.x;
										b.y = newOrigin.y;
										world.selectedLocation->setBounds(b);
										world.selectedLocation->props.setFloat("x", newOrigin.x);
										world.selectedLocation->props.setFloat("y", newOrigin.y);
									}
									else if (!leftButtonPressed)
									{
										editorDragging = false;
										editorResizeCorner = -1;
									}
								}
								else if (debugVisible)
								{
									if (leftButtonPressed && !leftButtonWasPressed)
									{
										editorResizeCorner = -1;
										if (world.selectedActor)
											editorResizeCorner = hitTestResizeCorner(world.getCamera(), world.selectedActor->getBounds(), { currMouseX, currMouseY }, editorResizeAnchorWorld);

										if (editorResizeCorner < 0)
										{
											world.selectedActor = world.pickActorAtPoint({ currMouseX, currMouseY });
											if (world.selectedActor)
											{
												f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
												editorDragOffset = world.selectedActor->getWorldPos() - worldPt;
												editorDragging = true;
											}
										}
									}
									else if (leftButtonPressed && editorResizeCorner >= 0 && world.selectedActor)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										bool shiftHeld = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
										f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, worldPt, shiftHeld, 8.0f);
										world.selectedActor->setSize(resized.w, resized.h);
										world.selectedActor->setWorldPos(resized.center());
									}
									else if (leftButtonPressed && editorDragging && world.selectedActor)
									{
										f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
										world.selectedActor->setWorldPos(worldPt + editorDragOffset);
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

							std::string currentWindowTitle = buildWindowTitle(world);
							if (currentWindowTitle != lastWindowTitle)
							{
								lastWindowTitle = currentWindowTitle;
								SDL_SetWindowTitle(window, lastWindowTitle.c_str());
							}

							world.render(renderer);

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
								renderDebugWindow(world, debugVisible, editorWin);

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
								renderDebugWindow(world, debugVisible, editorWin);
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
								world.selectedActor = nullptr;
								world.selectedLocation = nullptr;
								if (world.worldOverview)
								{
									world.worldOverview = false;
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
