#include "Animation.hpp"
#include "AudioEngine.hpp"
#include "Commands.hpp"
#include "FontEngine.hpp"
#include "Glyph.hpp"
#include "IqXmlLoader.hpp"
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
		std::filesystem::path uiFontPath = resolveAssetsRoot().parent_path() / "lib" / "imgui" / "misc" / "fonts" / "Roboto-Medium.ttf";
		if (!std::filesystem::exists(uiFontPath) || !rIo.Fonts->AddFontFromFileTTF(uiFontPath.string().c_str(), 16.0f))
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
		f32 popoutWinX = -1.0f;
		f32 popoutWinY = -1.0f;
		f32 popoutWinW = 560.0f;
		f32 popoutWinH = 720.0f;
		SDL_Window* pWindow = nullptr;
		SDL_Renderer* pRenderer = nullptr;
		ImGuiContext* pContext = nullptr;
		f32 appliedDpiScale = 1.0f;

		bool open()
		{
			bool retVal = pWindow != nullptr;
			if (!pWindow)
			{
				i32 openWidth = std::max(320, (i32)std::lround(popoutWinW));
				i32 openHeight = std::max(320, (i32)std::lround(popoutWinH));
				pWindow = SDL_CreateWindow(
				    "IconiQuest Editor",
				    openWidth,
				    openHeight,
				    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
				if (pWindow)
				{
					if (popoutWinX >= 0.0f && popoutWinY >= 0.0f)
						SDL_SetWindowPosition(pWindow, (i32)std::lround(popoutWinX), (i32)std::lround(popoutWinY));
					pRenderer = SDL_CreateRenderer(pWindow, NULL);
					if (!pRenderer)
					{
						SDL_DestroyWindow(pWindow);
						pWindow = nullptr;
					}
					else
					{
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
						retVal = true;
					}
				}
			}
			return retVal;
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

	bool isCodeProperty(const std::string& rKey)
	{
		return rKey.rfind("on", 0) == 0 && rKey.size() > 2 && std::isupper(static_cast<unsigned char>(rKey[2]));
	}

	void renderPropertyTable(const char* rLabel, PropertyDictionary& rProps, bool editable = false, bool showHeader = true, bool hideBoundsProps = false)
	{
		bool open = !showHeader || ImGui::CollapsingHeader(rLabel, ImGuiTreeNodeFlags_DefaultOpen);
		if (open)
		{
			static PropertyDictionary* codeEditProps = nullptr;
			static std::string codeEditKey;
			static char codeEditBuf[8192] = "";
			bool openCodePopup = false;

			f32 tableHeight = std::max(100.0f, ImGui::GetContentRegionAvail().y - (editable ? 34.0f : 0.0f));
			f32 rowH = ImGui::GetFrameHeightWithSpacing();
			f32 estimatedHeight = rowH * static_cast<f32>(rProps.allKeys().size() + 2);
			ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
			if (estimatedHeight > tableHeight)
				tableFlags |= ImGuiTableFlags_ScrollY;
			if (ImGui::BeginTable(rLabel, editable ? 4 : 3, tableFlags, ImVec2(0.0f, (estimatedHeight > tableHeight) ? tableHeight : 0.0f)))
			{
				ImGui::TableSetupColumn("Property");
				ImGui::TableSetupColumn("Value");
				ImGui::TableSetupColumn("State");
				if (editable)
					ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 56.0f);
				ImGui::TableHeadersRow();

				std::string keyToRemove;
				for (const std::string& rKey : rProps.allKeys())
				{
					if (!(hideBoundsProps && (rKey == "x" || rKey == "y" || rKey == "w" || rKey == "h" || rKey == "width" || rKey == "height" || rKey == "container")))
					{
						ImGui::PushID(rKey.c_str());
						ImGui::TableNextRow();
						ImGui::TableSetColumnIndex(0);
						ImGui::TextUnformatted(rKey.c_str());
						ImGui::TableSetColumnIndex(1);
						std::string value = rProps.get(rKey);
						if (editable)
						{
							bool isCode = isCodeProperty(rKey);
							char buf[1024] = {};
							std::snprintf(buf, sizeof(buf), "%s", value.c_str());
							if (isCode)
								ImGui::SetNextItemWidth(std::max(40.0f, ImGui::GetContentRegionAvail().x - 26.0f));
							else
								ImGui::SetNextItemWidth(-FLT_MIN);
							if (ImGui::InputText("##val", buf, sizeof(buf)))
								rProps.set(rKey, buf);
							if (isCode)
							{
								ImGui::SameLine(0.0f, 4.0f);
								if (ImGui::SmallButton("..."))
								{
									codeEditProps = &rProps;
									codeEditKey = rKey;
									std::string formatted = formatCode(value);
									std::snprintf(codeEditBuf, sizeof(codeEditBuf), "%s", formatted.c_str());
									openCodePopup = true;
								}
								if (ImGui::IsItemHovered())
									ImGui::SetTooltip("Edit BASIC code");
							}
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
				}

				if (!keyToRemove.empty())
					rProps.remove(keyToRemove);

				ImGui::EndTable();
			}

			if (openCodePopup)
				ImGui::OpenPopup("Edit BASIC Code");

			ImGui::SetNextWindowSize(ImVec2(520.0f, 380.0f), ImGuiCond_FirstUseEver);
			if (ImGui::BeginPopupModal("Edit BASIC Code", nullptr, ImGuiWindowFlags_None))
			{
				ImGui::Text("Property: %s", codeEditKey.c_str());
				ImGui::InputTextMultiline("##BasicCode", codeEditBuf, sizeof(codeEditBuf), ImVec2(-FLT_MIN, -36.0f));
				if (ImGui::Button("Save", ImVec2(100.0f, 0.0f)))
				{
					if (codeEditProps)
						codeEditProps->set(codeEditKey, unformatCode(codeEditBuf));
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f)))
				{
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}

			if (editable)
			{
				static char newKey[128] = "";
				static char newVal[256] = "";
				ImGui::PushID(rLabel);
				if (ImGui::BeginTable("##AddPropRow", 4, ImGuiTableFlags_None, ImVec2(0.0f, 0.0f)))
				{
					ImGui::TableSetupColumn("Property");
					ImGui::TableSetupColumn("Value");
					ImGui::TableSetupColumn("State");
					ImGui::TableSetupColumn("##Actions", ImGuiTableColumnFlags_WidthFixed, 56.0f);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::SetNextItemWidth(-FLT_MIN);
					ImGui::InputTextWithHint("##newKey", "Property", newKey, sizeof(newKey));
					ImGui::TableSetColumnIndex(1);
					ImGui::SetNextItemWidth(-FLT_MIN);
					ImGui::InputTextWithHint("##newVal", "Value", newVal, sizeof(newVal));
					ImGui::TableSetColumnIndex(3);
					if (ImGui::Button("Add", ImVec2(-FLT_MIN, 0.0f)) && newKey[0] != '\0')
					{
						rProps.set(newKey, newVal);
						newKey[0] = '\0';
						newVal[0] = '\0';
					}
					ImGui::EndTable();
				}
				ImGui::PopID();
			}
		}
	}

	struct PendingReparent
	{
		observer_ptr<Glyph> child = nullptr;
		observer_ptr<Glyph> newParent = nullptr;
		bool active = false;
	};

	struct PendingPodAssign
	{
		observer_ptr<Glyph> glyph = nullptr;
		std::string podName;
		i32 slotIndex = -1;
		bool active = false;
	};

	void renderActorNode(observer_ptr<Glyph> pActor, observer_ptr<Glyph>& rSelectedActor, PendingReparent& rPendingReparent)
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
				Glyph* rawPtr = pActor.get();
				ImGui::SetDragDropPayload("IQ_ACTOR_PTR", &rawPtr, sizeof(Glyph*));
				ImGui::Text("Move %s", pActor->getName().c_str());
				ImGui::EndDragDropSource();
			}

			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_ACTOR_PTR"))
				{
					Glyph* dropped = *static_cast<Glyph* const*>(payload->Data);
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
					renderActorNode(observer_ptr<Glyph>(pChild.get()), rSelectedActor, rPendingReparent);

				ImGui::TreePop();
			}
		}
	}

	std::string generateUniqueActorName(const Location& rLocation, const std::string& rBase = "glyph")
	{
		std::string retVal = rBase + "_new";
		bool found = false;
		for (i32 i = 1; i < 10000 && !found; ++i)
		{
			std::string candidate = fmt::format("{}_{}", rBase, i);
			if (!rLocation.findActor(candidate))
			{
				retVal = candidate;
				found = true;
			}
		}
		return retVal;
	}

	std::string generateUniqueLocationName(const World& rWorld, const std::string& rBase = "location")
	{
		std::string retVal = rBase + "_new";
		bool found = false;
		for (i32 i = 1; i < 10000 && !found; ++i)
		{
			std::string candidate = fmt::format("{}_{}", rBase, i);
			if (!rWorld.findLocation(candidate))
			{
				retVal = candidate;
				found = true;
			}
		}
		return retVal;
	}

	std::string podAnchorX(PodCorner corner)
	{
		std::string retVal = "left";
		if (corner == PodCorner::TopRight || corner == PodCorner::BottomRight)
			retVal = "right";
		return retVal;
	}

	std::string podAnchorY(PodCorner corner)
	{
		std::string retVal = "top";
		if (corner == PodCorner::BottomLeft || corner == PodCorner::BottomRight)
			retVal = "bottom";
		return retVal;
	}

	void setPodCornerFromAnchors(Pod& rPod, const std::string& rXAnchor, const std::string& rYAnchor)
	{
		bool xRight = rXAnchor == "right";
		bool yBottom = rYAnchor == "bottom";
		if (!xRight && !yBottom)
			rPod.corner = PodCorner::TopLeft;
		else if (xRight && !yBottom)
			rPod.corner = PodCorner::TopRight;
		else if (!xRight && yBottom)
			rPod.corner = PodCorner::BottomLeft;
		else
			rPod.corner = PodCorner::BottomRight;
	}

	i32 hitTestResizeCorner(const Camera& rCamera, const f32Rectangle& rWorldBounds, const f32Point& rMousePt, f32Point& rOutAnchorWorld)
	{
		i32 retVal = -1;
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
		for (i32 c = 0; c < 4 && retVal < 0; ++c)
		{
			if (screenCorners[c].distance(rMousePt) <= 10.0f)
			{
				rOutAnchorWorld = oppositeWorld[c];
				retVal = c;
			}
		}
		return retVal;
	}

	i32 hitTestResizeCornerScreen(const f32Rectangle& rScreenBounds, const f32Point& rMousePt, f32Point& rOutAnchorScreen)
	{
		i32 retVal = -1;
		f32Point screenCorners[4] = {
			{ rScreenBounds.x, rScreenBounds.y },
			{ rScreenBounds.x + rScreenBounds.w, rScreenBounds.y },
			{ rScreenBounds.x, rScreenBounds.y + rScreenBounds.h },
			{ rScreenBounds.x + rScreenBounds.w, rScreenBounds.y + rScreenBounds.h }
		};
		f32Point oppositeScreen[4] = {
			{ rScreenBounds.x + rScreenBounds.w, rScreenBounds.y + rScreenBounds.h },
			{ rScreenBounds.x, rScreenBounds.y + rScreenBounds.h },
			{ rScreenBounds.x + rScreenBounds.w, rScreenBounds.y },
			{ rScreenBounds.x, rScreenBounds.y }
		};
		for (i32 c = 0; c < 4 && retVal < 0; ++c)
		{
			if (screenCorners[c].distance(rMousePt) <= 10.0f)
			{
				rOutAnchorScreen = oppositeScreen[c];
				retVal = c;
			}
		}
		return retVal;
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

	struct EditorPrefs
	{
		bool poppedOut = false;
		f32 winX = 20.0f;
		f32 winY = 20.0f;
		f32 winW = 780.0f;
		f32 winH = 560.0f;
		f32 propsWidth = -1.0f;
		f32 popoutWinX = -1.0f;
		f32 popoutWinY = -1.0f;
		f32 popoutWinW = 560.0f;
		f32 popoutWinH = 720.0f;
	};

	EditorPrefs loadEditorPrefs()
	{
		EditorPrefs prefs;
		std::filesystem::path prefsPath = getEditorPrefsPath();
		if (!prefsPath.empty())
		{
			std::ifstream in(prefsPath);
			std::string line;
			while (std::getline(in, line))
			{
				if (line.rfind("poppedOut=", 0) == 0)
					prefs.poppedOut = (line.substr(10) == "1" || line.substr(10) == "true");
				else if (line.rfind("winX=", 0) == 0)
					prefs.winX = std::stof(line.substr(5));
				else if (line.rfind("winY=", 0) == 0)
					prefs.winY = std::stof(line.substr(5));
				else if (line.rfind("winW=", 0) == 0)
					prefs.winW = std::stof(line.substr(5));
				else if (line.rfind("winH=", 0) == 0)
					prefs.winH = std::stof(line.substr(5));
				else if (line.rfind("propsWidth=", 0) == 0)
					prefs.propsWidth = std::stof(line.substr(11));
				else if (line.rfind("popoutWinX=", 0) == 0)
					prefs.popoutWinX = std::stof(line.substr(11));
				else if (line.rfind("popoutWinY=", 0) == 0)
					prefs.popoutWinY = std::stof(line.substr(11));
				else if (line.rfind("popoutWinW=", 0) == 0)
					prefs.popoutWinW = std::stof(line.substr(11));
				else if (line.rfind("popoutWinH=", 0) == 0)
					prefs.popoutWinH = std::stof(line.substr(11));
			}
		}
		return prefs;
	}

	void saveEditorPrefs(const EditorPrefs& rPrefs)
	{
		std::filesystem::path prefsPath = getEditorPrefsPath();
		if (!prefsPath.empty())
		{
			std::ofstream out(prefsPath, std::ios::trunc);
			if (out.is_open())
			{
				out << "poppedOut=" << (rPrefs.poppedOut ? "1" : "0") << "\n";
				out << "winX=" << rPrefs.winX << "\n";
				out << "winY=" << rPrefs.winY << "\n";
				out << "winW=" << rPrefs.winW << "\n";
				out << "winH=" << rPrefs.winH << "\n";
				out << "propsWidth=" << rPrefs.propsWidth << "\n";
				out << "popoutWinX=" << rPrefs.popoutWinX << "\n";
				out << "popoutWinY=" << rPrefs.popoutWinY << "\n";
				out << "popoutWinW=" << rPrefs.popoutWinW << "\n";
				out << "popoutWinH=" << rPrefs.popoutWinH << "\n";
			}
		}
	}

	void saveEditorPopOutPref(bool poppedOut)
	{
		EditorPrefs prefs = loadEditorPrefs();
		prefs.poppedOut = poppedOut;
		saveEditorPrefs(prefs);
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

	enum class EditorSelectionType
	{
		None,
		World,
		Location,
		Glyph,
		Pod,
		PodGlyph
	};

	void renderDebugWindow(World& rWorld, bool& rVisible, EditorWindowState& rEditorWin, bool& rEditorEditMode)
	{
		static EditorSelectionType editorSelection = EditorSelectionType::None;
		static observer_ptr<Pod> selectedPod = nullptr;
		static i32 selectedPodSlot = -1;
		static std::string selectedPodLabel;

		observer_ptr<Glyph>& selectedActor = rWorld.selectedActor;
		if (selectedActor)
		{
			editorSelection = EditorSelectionType::Glyph;
			selectedPod = nullptr;
			selectedPodSlot = -1;
		}
		else if (rWorld.selectedLocation)
		{
			editorSelection = EditorSelectionType::Location;
			selectedPod = nullptr;
			selectedPodSlot = -1;
		}
		else if (!rWorld.clickedPodName.empty() && rWorld.clickedPodSlot >= 0)
		{
			observer_ptr<Pod> pPod = rWorld.findPod(rWorld.clickedPodName);
			if (pPod)
			{
				selectedPod = pPod;
				selectedPodSlot = rWorld.clickedPodSlot;
				selectedPodLabel = capitalizeFirst(pPod->name) + " Pod";
				editorSelection = EditorSelectionType::PodGlyph;
			}
		}

		static EditorPrefs savedPrefs = loadEditorPrefs();
		ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None;
		if (rEditorWin.poppedOut)
		{
			ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
			ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize, ImGuiCond_Always);
			windowFlags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;
		}
		else
		{
			ImGui::SetNextWindowPos(ImVec2(savedPrefs.winX, savedPrefs.winY), ImGuiCond_Always);
			ImGui::SetNextWindowSize(ImVec2(savedPrefs.winW, savedPrefs.winH), ImGuiCond_Always);
			ImGui::SetNextWindowCollapsed(false, ImGuiCond_FirstUseEver);
		}

		if (ImGui::Begin("Editor / Debug", &rVisible, windowFlags))
		{
			static f32 propsWidth = savedPrefs.propsWidth;
			const f32 splitterWidth = 6.0f;
			f32 availWidth = ImGui::GetContentRegionAvail().x;
			if (propsWidth < 0.0f)
				propsWidth = availWidth * 0.5f;
			f32 minLeftWidth = 180.0f;
			f32 minPropsWidth = 200.0f;
			if (availWidth > minLeftWidth + minPropsWidth + splitterWidth)
				propsWidth = std::clamp(propsWidth, minPropsWidth, availWidth - minLeftWidth - splitterWidth);
			f32 leftWidth = std::max(100.0f, availWidth - propsWidth - splitterWidth);

			ImGui::BeginChild("EditorTreePane", ImVec2(leftWidth, 0.0f), ImGuiChildFlags_None);

			static std::string lastSaveMessage;
			auto findNextExportPath = [](const std::filesystem::path& rDir, const char* pStem, const char* pExt) {
				std::filesystem::path retVal;
				for (i32 idx = 0; idx < 1000 && retVal.empty(); ++idx)
				{
					char filename[64] = "";
					std::snprintf(filename, sizeof(filename), "%s%03d%s", pStem, idx, pExt);
					std::filesystem::path candidate = rDir / filename;
					if (!std::filesystem::exists(candidate))
						retVal = candidate;
				}
				return retVal;
			};
			if (ImGui::Button("Save"))
			{
				char* prefPath = SDL_GetPrefPath("IconiQuest", "IconiQuest");
				if (prefPath)
				{
					std::filesystem::path saveDir(prefPath);
					SDL_free(prefPath);
					std::filesystem::path savePath = findNextExportPath(saveDir, "save", ".xml");
					if (!savePath.empty() && IqXmlLoader::saveWorld(rWorld, savePath.string()))
						lastSaveMessage = "Saved " + savePath.filename().string();
					else
						lastSaveMessage = "Save failed";
				}
			}
			ImGui::SameLine();
			if (ImGui::Button("Copy"))
			{
				std::string worldXml;
				if (IqXmlLoader::saveWorldToString(rWorld, worldXml) && SDL_SetClipboardText(worldXml.c_str()))
					lastSaveMessage = "Copied XML to clipboard";
				else
					lastSaveMessage = "Copy failed";
			}
			ImGui::SameLine();
			if (!lastSaveMessage.empty())
			{
				ImGui::TextDisabled("%s", lastSaveMessage.c_str());
			}
			if (ImGui::Button(rEditorWin.poppedOut ? "Dock In Game" : "Pop Out Window"))
				rEditorWin.toggleRequested = true;
			ImGui::SameLine();
			observer_ptr<Location> pLocation = rWorld.getCurrentLocation();
			if (pLocation)
				ImGui::Text("Current Location: %s", pLocation->getName().c_str());
			else
				ImGui::TextUnformatted("Current Location: none");
			ImGui::SameLine();
			ImGui::BeginDisabled(!rEditorEditMode);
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
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button(rEditorEditMode ? "Mode: Edit" : "Mode: Play"))
			{
				rEditorEditMode = !rEditorEditMode;
				if (!rEditorEditMode)
				{
					rWorld.clearEditFocus();
					selectedActor = nullptr;
					rWorld.selectedLocation = nullptr;
					selectedPod = nullptr;
					selectedPodSlot = -1;
					rWorld.clickedPodName.clear();
					rWorld.clickedPodSlot = -1;
					editorSelection = EditorSelectionType::None;
					if (rWorld.worldOverview)
					{
						rWorld.worldOverview = false;
						if (pLocation)
							rWorld.getCamera().frameRect(pLocation->getBounds(), 0.25f, "cubicOut");
					}
				}
				else
				{
					rWorld.clearEditFocus();
					const std::vector<Pod>& rPods = rWorld.getPods();
					for (uindex podIndex = 0; (podIndex < rPods.size()) && !rWorld.editFocusLocked; ++podIndex)
					{
						const Pod& rPod = rPods[podIndex];
						if (rPod.definedInMap && rPod.isExpanded)
						{
							rWorld.lockEditFocusToPod(rPod.name);
							rWorld.clickedPodName = rPod.name;
							rWorld.clickedPodSlot = -1;
						}
					}
				}
			}

			PendingPodAssign pendingPodAssign;
			std::string worldHeader = editorIcon(EditorIconWorld) + "  World";
			if (ImGui::CollapsingHeader(worldHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				bool worldSelected = (editorSelection == EditorSelectionType::World && !selectedActor && !rWorld.selectedLocation);
				if (ImGui::Selectable("World Properties", worldSelected))
				{
					selectedActor = nullptr;
					rWorld.selectedLocation = nullptr;
					selectedPod = nullptr;
					selectedPodSlot = -1;
					rWorld.clickedPodName.clear();
					rWorld.clickedPodSlot = -1;
					editorSelection = EditorSelectionType::World;
				}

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
						pNewLoc->props.setOrg("x", fmt::format("{}", nextX));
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
				observer_ptr<Glyph> pendingMoveActor = nullptr;
				observer_ptr<Location> pendingMoveTargetLoc = nullptr;

				for (const auto& pLoc : rWorld.getLocations())
				{
					if (pLoc)
					{
						bool isCurrent = (pLoc.get() == pLocation.get());
						std::string locLabel = fmt::format("{} {} ({})", editorIcon(EditorIconLocation), pLoc->getName(), pLoc->getAllActors().size());
						if (isCurrent)
							locLabel += " [current]";

						ImGuiTreeNodeFlags locFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
						if (isCurrent)
							locFlags |= ImGuiTreeNodeFlags_Selected | ImGuiTreeNodeFlags_DefaultOpen;

						bool locOpen = ImGui::TreeNodeEx(pLoc.get(), locFlags, "%s", locLabel.c_str());
						if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
						{
							selectedActor = nullptr;
							selectedPod = nullptr;
							selectedPodSlot = -1;
							rWorld.clickedPodName.clear();
							rWorld.clickedPodSlot = -1;
							rWorld.selectedLocation = pLoc.get();
							editorSelection = EditorSelectionType::Location;
							if (!isCurrent && !rWorld.worldOverview)
							{
								rWorld.changeLocation(pLoc->getName(), 0.25f, "cubicOut");
								pLocation = rWorld.getCurrentLocation();
							}
						}

						if (ImGui::BeginDragDropTarget())
						{
							if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_ACTOR_PTR"))
							{
								Glyph* dropped = *static_cast<Glyph* const*>(payload->Data);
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
							f32 availW = ImGui::GetContentRegionAvail().x;
							f32 spacing = ImGui::GetStyle().ItemSpacing.x;
							f32 buttonW = ImGui::CalcTextSize("+ Add Glyph").x + ImGui::GetStyle().FramePadding.x * 2.0f;
							f32 nameW = std::max(140.0f * ImGui::GetIO().FontGlobalScale, availW - buttonW - spacing);

							ImGui::SetNextItemWidth(nameW);
							ImGui::InputTextWithHint("##newActorName", "New glyph name", newActorName, sizeof(newActorName));
							ImGui::SameLine();
							if (ImGui::Button("+ Add Glyph"))
							{
								std::string actorName = newActorName[0] != '\0' ? std::string(newActorName) : generateUniqueActorName(*pLoc);
								if (!pLoc->findActor(actorName))
								{
									bool addAsChild = (selectedActor && selectedActor->getLocation() == pLoc.get());
									f32Point localPos = addAsChild ? f32Point(40.0f, 40.0f) : f32Point(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
									auto pNewActor = std::make_unique<Glyph>(actorName, pLoc.get(), localPos, f32Size(64.0f, 64.0f));
									pNewActor->props.setOrg("glyph", "glyphMouse");
									observer_ptr<Glyph> pAdded = pNewActor.get();
									if (addAsChild)
										selectedActor->addChild(std::move(pNewActor));
									else
										pLoc->addActor(std::move(pNewActor));
									selectedActor = pAdded;
									newActorName[0] = '\0';
								}
							}

							for (const auto& pActor : pLoc->getActors())
								renderActorNode(observer_ptr<Glyph>(pActor.get()), selectedActor, pendingReparent);

							if (pendingReparent.active && !pendingReparentLoc && pendingReparent.child && pendingReparent.child->getLocation() == pLoc.get())
								pendingReparentLoc = pLoc.get();

							ImGui::PopID();
							ImGui::TreePop();
						}
					}
				}

				if (pendingReparent.active && pendingReparent.child && pendingReparentLoc)
				{
					rWorld.detachActorFromPod(pendingReparent.child);
					pendingReparentLoc->reparentActor(pendingReparent.child, pendingReparent.newParent);
				}
				else if (pendingMoveActor && pendingMoveTargetLoc)
				{
					rWorld.detachActorFromPod(pendingMoveActor);
					f32Point localOffset(pendingMoveTargetLoc->getBounds().w * 0.5f, pendingMoveTargetLoc->getBounds().h * 0.5f);
					pendingMoveTargetLoc->takeActor(pendingMoveActor);
					pendingMoveActor->setPos(localOffset);
				}
			}

			if (ImGui::CollapsingHeader("Pods", ImGuiTreeNodeFlags_DefaultOpen))
			{
				std::vector<Pod>& rPods = rWorld.getPods();
				for (uindex podIndex = 0; podIndex < rPods.size(); ++podIndex)
				{
					Pod& rPod = rPods[podIndex];
					if (rPod.definedInMap)
					{
						std::string podName = rPod.name.empty() ? ("Pod " + std::to_string((int)podIndex + 1)) : capitalizeFirst(rPod.name);
						std::string podLabel = editorIcon(EditorIconInventory) + " " + podName + " (" + std::to_string(rPod.slots.size()) + ")";
						ImGuiTreeNodeFlags podFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
						if (editorSelection == EditorSelectionType::Pod && selectedPod == &rPod && selectedPodSlot < 0)
							podFlags |= ImGuiTreeNodeFlags_Selected;
						bool podOpen = ImGui::TreeNodeEx(&rPod, podFlags, "%s", podLabel.c_str());
						if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
						{
							selectedActor = nullptr;
							rWorld.selectedLocation = nullptr;
							selectedPod = &rPod;
							selectedPodSlot = -1;
							rWorld.clickedPodName = rPod.name;
							rWorld.clickedPodSlot = -1;
							selectedPodLabel = podName + " Pod";
							editorSelection = EditorSelectionType::Pod;
						}

						if (podOpen)
						{
							ImGui::PushID(&rPod);
							static char newPodGlyphName[128] = "";
							f32 availW = ImGui::GetContentRegionAvail().x;
							f32 spacing = ImGui::GetStyle().ItemSpacing.x;
							f32 buttonW = ImGui::CalcTextSize("+ Add Glyph").x + ImGui::GetStyle().FramePadding.x * 2.0f;
							f32 nameW = std::max(140.0f * ImGui::GetIO().FontGlobalScale, availW - buttonW - spacing);

							ImGui::SetNextItemWidth(nameW);
							ImGui::InputTextWithHint("##newPodGlyphName", "New glyph name", newPodGlyphName, sizeof(newPodGlyphName));
							ImGui::SameLine();
							if (ImGui::Button("+ Add Glyph"))
							{
								Pod::Slot slot;
								slot.name = newPodGlyphName[0] != '\0' ? std::string(newPodGlyphName) : ("glyph_" + std::to_string((int)rPod.slots.size() + 1));
								slot.glyphName = "glyphMouse";
								slot.bounds = f32Rectangle(16.0f + (f32)(rPod.slots.size() % 4) * 56.0f, 16.0f + (f32)(rPod.slots.size() / 4) * 56.0f, 44.0f, 44.0f);
								slot.props.setOrg("name", slot.name);
								slot.props.setOrg("glyph", slot.glyphName);
								slot.props.setFloat("x", slot.bounds.x);
								slot.props.setFloat("y", slot.bounds.y);
								slot.props.setFloat("w", slot.bounds.w);
								slot.props.setFloat("h", slot.bounds.h);
								rPod.slots.push_back(slot);
								selectedActor = nullptr;
								rWorld.selectedLocation = nullptr;
								selectedPod = &rPod;
								selectedPodSlot = (i32)rPod.slots.size() - 1;
								rWorld.clickedPodName = rPod.name;
								rWorld.clickedPodSlot = selectedPodSlot;
								selectedPodLabel = podName + " Pod";
								editorSelection = EditorSelectionType::PodGlyph;
								newPodGlyphName[0] = '\0';
							}

							for (uindex slotIndex = 0; slotIndex < rPod.slots.size(); ++slotIndex)
							{
								const Pod::Slot& rSlot = rPod.slots[slotIndex];
								std::string slotName = rSlot.name.empty() ? ("glyph_" + std::to_string((int)slotIndex + 1)) : rSlot.name;
								std::string slotLabel = editorIcon(EditorIconActor) + " " + slotName;
								bool selected = editorSelection == EditorSelectionType::PodGlyph && selectedPod == &rPod && selectedPodSlot == (i32)slotIndex;
								observer_ptr<Glyph> pAcceptedGlyph = nullptr;
								for (uindex invIndex = 0; invIndex < rWorld.inventoryItems.size() && !pAcceptedGlyph; ++invIndex)
								{
									observer_ptr<Glyph> candidate = rWorld.inventoryItems[invIndex];
									if (candidate && candidate->props.get("container") == slotName)
										pAcceptedGlyph = candidate;
								}
								bool hasChild = pAcceptedGlyph != nullptr;
								ImGuiTreeNodeFlags slotFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
								if (selected)
									slotFlags |= ImGuiTreeNodeFlags_Selected;
								if (!hasChild)
									slotFlags |= ImGuiTreeNodeFlags_Leaf;
								bool slotOpen = ImGui::TreeNodeEx((void*)(&rSlot), slotFlags, "%s", slotLabel.c_str());
								if (ImGui::BeginDragDropTarget())
								{
									if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_ACTOR_PTR"))
									{
										Glyph* dropped = *static_cast<Glyph* const*>(payload->Data);
										if (dropped)
										{
											pendingPodAssign.glyph = dropped;
											pendingPodAssign.podName = rPod.name;
											pendingPodAssign.slotIndex = (i32)slotIndex;
											pendingPodAssign.active = true;
										}
									}
									ImGui::EndDragDropTarget();
								}
								if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
								{
									selectedActor = nullptr;
									rWorld.selectedLocation = nullptr;
									selectedPod = &rPod;
									selectedPodSlot = (i32)slotIndex;
									rWorld.clickedPodName = rPod.name;
									rWorld.clickedPodSlot = selectedPodSlot;
									selectedPodLabel = podName + " Pod";
									editorSelection = EditorSelectionType::PodGlyph;
								}
								if (slotOpen)
								{
									if (hasChild)
									{
										std::string childLabel = editorIcon(EditorIconActor) + " " + pAcceptedGlyph->getName();
										bool childSelected = (selectedActor == pAcceptedGlyph);
										ImGui::Indent();
										if (ImGui::Selectable(childLabel.c_str(), childSelected))
										{
											selectedActor = pAcceptedGlyph;
											rWorld.selectedLocation = nullptr;
											selectedPod = nullptr;
											selectedPodSlot = -1;
											rWorld.clickedPodName.clear();
											rWorld.clickedPodSlot = -1;
											editorSelection = EditorSelectionType::Glyph;
										}
										if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
										{
											Glyph* rawPtr = pAcceptedGlyph.get();
											ImGui::SetDragDropPayload("IQ_ACTOR_PTR", &rawPtr, sizeof(Glyph*));
											ImGui::Text("Move %s", pAcceptedGlyph->getName().c_str());
											ImGui::EndDragDropSource();
										}
										ImGui::Unindent();
									}
									ImGui::TreePop();
								}
							}
							ImGui::PopID();
							ImGui::TreePop();
						}
					}
				}
			}
			if (pendingPodAssign.active && pendingPodAssign.glyph)
				rWorld.assignActorToPodSlot(pendingPodAssign.glyph, pendingPodAssign.podName, pendingPodAssign.slotIndex);
			ImGui::EndChild();

			ImGui::SameLine(0.0f, 0.0f);
			ImGui::InvisibleButton("##EditorSplitter", ImVec2(splitterWidth, ImGui::GetContentRegionAvail().y));
			if (ImGui::IsItemHovered() || ImGui::IsItemActive())
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			if (ImGui::IsItemActive())
				propsWidth -= ImGui::GetIO().MouseDelta.x;
			if (availWidth > minLeftWidth + minPropsWidth + splitterWidth)
				propsWidth = std::clamp(propsWidth, minPropsWidth, availWidth - minLeftWidth - splitterWidth);
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			ImVec2 sMin = ImGui::GetItemRectMin();
			ImVec2 sMax = ImGui::GetItemRectMax();
			ImU32 splitterCol = ImGui::IsItemHovered() || ImGui::IsItemActive() ? IM_COL32(160, 160, 180, 200) : IM_COL32(90, 90, 100, 140);
			drawList->AddLine(ImVec2((sMin.x + sMax.x) * 0.5f, sMin.y), ImVec2((sMin.x + sMax.x) * 0.5f, sMax.y), splitterCol, 2.0f);

			bool layoutChanged = false;
			if (!rEditorWin.poppedOut)
			{
				ImVec2 wp = ImGui::GetWindowPos();
				ImVec2 ws = ImGui::GetWindowSize();
				if (wp.x != savedPrefs.winX || wp.y != savedPrefs.winY || ws.x != savedPrefs.winW || ws.y != savedPrefs.winH)
				{
					savedPrefs.winX = wp.x;
					savedPrefs.winY = wp.y;
					savedPrefs.winW = ws.x;
					savedPrefs.winH = ws.y;
					layoutChanged = true;
				}
			}
			else if (rEditorWin.pWindow)
			{
				i32 popX = 0;
				i32 popY = 0;
				i32 popW = 0;
				i32 popH = 0;
				SDL_GetWindowPosition(rEditorWin.pWindow, &popX, &popY);
				SDL_GetWindowSize(rEditorWin.pWindow, &popW, &popH);
				if ((f32)popX != savedPrefs.popoutWinX || (f32)popY != savedPrefs.popoutWinY || (f32)popW != savedPrefs.popoutWinW || (f32)popH != savedPrefs.popoutWinH)
				{
					savedPrefs.popoutWinX = (f32)popX;
					savedPrefs.popoutWinY = (f32)popY;
					savedPrefs.popoutWinW = (f32)popW;
					savedPrefs.popoutWinH = (f32)popH;
					layoutChanged = true;
				}
				rEditorWin.popoutWinX = (f32)popX;
				rEditorWin.popoutWinY = (f32)popY;
				rEditorWin.popoutWinW = (f32)popW;
				rEditorWin.popoutWinH = (f32)popH;
			}
			if (propsWidth != savedPrefs.propsWidth)
			{
				savedPrefs.propsWidth = propsWidth;
				layoutChanged = true;
			}
			if (savedPrefs.poppedOut != rEditorWin.poppedOut)
			{
				savedPrefs.poppedOut = rEditorWin.poppedOut;
				layoutChanged = true;
			}
			if (layoutChanged)
				saveEditorPrefs(savedPrefs);

			ImGui::SameLine(0.0f, 0.0f);
			if (ImGui::BeginChild("PropertiesPane", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
			{
				ImGui::TextUnformatted("Properties");
				ImGui::Separator();
				if (selectedActor)
				{
					ImGui::AlignTextToFramePadding();
					ImGui::Text("%s  Glyph:", editorIcon(EditorIconActor).c_str());
					ImGui::SameLine();
					char actorNameBuf[128] = "";
					std::snprintf(actorNameBuf, sizeof(actorNameBuf), "%s", selectedActor->getName().c_str());
					ImGui::SetNextItemWidth(160.0f);
					if (ImGui::InputText("##ActorName", actorNameBuf, sizeof(actorNameBuf)))
					{
						std::string newName(actorNameBuf);
						if (!newName.empty())
							selectedActor->setName(newName);
					}
					ImGui::SameLine();
					if (ImGui::Button("Delete Glyph"))
					{
						observer_ptr<Location> pActorLoc = selectedActor->getLocation();
						if (pActorLoc)
							pActorLoc->removeActor(selectedActor);
						selectedActor = nullptr;
						editorSelection = EditorSelectionType::None;
					}
					if (selectedActor)
						ImGui::TextDisabled("ID: %s", selectedActor->getId().c_str());

					if (selectedActor)
					{
						observer_ptr<Location> pActorLoc = selectedActor->getLocation();
						if (pActorLoc)
						{
							observer_ptr<Glyph> currParent = selectedActor->getParent();
							std::string parentName = currParent ? currParent->getName() : "(Location Root)";
							if (ImGui::BeginCombo("Parent", parentName.c_str()))
							{
								if (ImGui::Selectable("(Location Root)", !currParent))
									pActorLoc->reparentActor(selectedActor, nullptr);

								for (observer_ptr<Glyph> candidate : pActorLoc->getAllActors())
								{
									if (candidate && candidate != selectedActor && !candidate->isDescendantOf(selectedActor))
									{
										bool isSelected = (currParent == candidate);
										if (ImGui::Selectable(candidate->getName().c_str(), isSelected))
											pActorLoc->reparentActor(selectedActor, candidate);
									}
								}
								ImGui::EndCombo();
							}
						}

						if (ImGui::BeginCombo("Move to Location", selectedActor->getLocation() ? selectedActor->getLocation()->getName().c_str() : "(none)"))
						{
							for (const auto& pLoc : rWorld.getLocations())
							{
								if (pLoc)
								{
									bool isCurrent = (selectedActor->getLocation() == pLoc.get());
									if (ImGui::Selectable(pLoc->getName().c_str(), isCurrent) && !isCurrent)
									{
										f32Point localOffset(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
										pLoc->takeActor(selectedActor);
										selectedActor->setPos(localOffset);
									}
								}
							}
							ImGui::EndCombo();
						}

						f32Point pos = selectedActor->getPos();
						f32Point worldPos = selectedActor->getWorldPos();
						f32 size[2] = { selectedActor->getWidth(), selectedActor->getHeight() };
						f32 numW = ImGui::CalcTextSize("9999.9").x + ImGui::GetStyle().FramePadding.x * 2.0f + 4.0f;

						ImGui::AlignTextToFramePadding();
						ImGui::TextUnformatted("Pos(");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorPosX", &pos.x, 1.0f, 0.0f, 0.0f, "%.1f"))
							selectedActor->setPos(pos);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(",");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorPosY", &pos.y, 1.0f, 0.0f, 0.0f, "%.1f"))
							selectedActor->setPos(pos);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(") Size(");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorSizeW", &size[0], 1.0f, 1.0f, 4096.0f, "%.1f"))
							selectedActor->setSize(size[0], size[1]);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(",");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorSizeH", &size[1], 1.0f, 1.0f, 4096.0f, "%.1f"))
							selectedActor->setSize(size[0], size[1]);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(")");

						std::string tintHex = selectedActor->props.get("tint");
						Color tintColor = tintHex.empty() ? Color(255, 255, 255, 255) : Color::fromHex(tintHex);
						f32 tintRgba[4] = { tintColor.r / 255.0f, tintColor.g / 255.0f, tintColor.b / 255.0f, tintColor.a / 255.0f };
						if (ImGui::ColorEdit4("Tint", tintRgba, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar))
						{
							u8 r = static_cast<u8>(std::clamp(tintRgba[0] * 255.0f, 0.0f, 255.0f));
							u8 g = static_cast<u8>(std::clamp(tintRgba[1] * 255.0f, 0.0f, 255.0f));
							u8 b = static_cast<u8>(std::clamp(tintRgba[2] * 255.0f, 0.0f, 255.0f));
							u8 a = static_cast<u8>(std::clamp(tintRgba[3] * 255.0f, 0.0f, 255.0f));
							selectedActor->props.set("tint", (a < 255) ? fmt::format("#{:02X}{:02X}{:02X}{:02X}", r, g, b, a) : fmt::format("#{:02X}{:02X}{:02X}", r, g, b));
						}
						if (!tintHex.empty())
						{
							ImGui::SameLine();
							if (ImGui::SmallButton("Clear##Tint"))
								selectedActor->props.remove("tint");
						}
						ImGui::SameLine();
						ImGui::AlignTextToFramePadding();
						ImGui::TextUnformatted("World Pos(");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorWorldPosX", &worldPos.x, 1.0f, 0.0f, 0.0f, "%.1f"))
							selectedActor->setWorldPos(worldPos);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(",");
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::SetNextItemWidth(numW);
						if (ImGui::DragFloat("##ActorWorldPosY", &worldPos.y, 1.0f, 0.0f, 0.0f, "%.1f"))
							selectedActor->setWorldPos(worldPos);
						ImGui::SameLine(0.0f, 0.0f);
						ImGui::TextUnformatted(")");

						renderPropertyTable("Glyph Properties", selectedActor->props, true, false, true);
					}
				}
				else if (rWorld.selectedLocation)
				{
					observer_ptr<Location> selLoc = rWorld.selectedLocation;
					ImGui::AlignTextToFramePadding();
					ImGui::Text("%s  Location:", editorIcon(EditorIconLocation).c_str());
					ImGui::SameLine();
					char locNameBuf[128] = "";
					std::snprintf(locNameBuf, sizeof(locNameBuf), "%s", selLoc->getName().c_str());
					ImGui::SetNextItemWidth(180.0f);
					if (ImGui::InputText("##LocationName", locNameBuf, sizeof(locNameBuf)))
					{
						std::string newName(locNameBuf);
						if (!newName.empty() && !rWorld.findLocation(newName))
							selLoc->setName(newName);
					}
					ImGui::TextDisabled("ID: %s", selLoc->getId().c_str());

					f32Rectangle bounds = selLoc->getBounds();
					f32 pos[2] = { bounds.x, bounds.y };
					f32 size[2] = { bounds.w, bounds.h };
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted("Pos(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##LocPos", pos, 1.0f, 0.0f, 0.0f, "%.1f"))
					{
						bounds.x = pos[0];
						bounds.y = pos[1];
						selLoc->setBounds(bounds);
						selLoc->props.setFloat("x", bounds.x);
						selLoc->props.setFloat("y", bounds.y);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")  Size(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##LocSize", size, 1.0f, 16.0f, 8192.0f, "%.1f"))
					{
						bounds.w = size[0];
						bounds.h = size[1];
						selLoc->setBounds(bounds);
						selLoc->props.setFloat("w", bounds.w);
						selLoc->props.setFloat("h", bounds.h);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")");

					std::string bgHex = selLoc->props.get("colorBackground");
					Color bgColor = bgHex.empty() ? Color(0, 0, 0, 255) : Color::fromHex(bgHex);
					f32 bgRgba[4] = { bgColor.r / 255.0f, bgColor.g / 255.0f, bgColor.b / 255.0f, bgColor.a / 255.0f };
					if (ImGui::ColorEdit4("Background", bgRgba, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar))
					{
						u8 r = static_cast<u8>(std::clamp(bgRgba[0] * 255.0f, 0.0f, 255.0f));
						u8 g = static_cast<u8>(std::clamp(bgRgba[1] * 255.0f, 0.0f, 255.0f));
						u8 b = static_cast<u8>(std::clamp(bgRgba[2] * 255.0f, 0.0f, 255.0f));
						u8 a = static_cast<u8>(std::clamp(bgRgba[3] * 255.0f, 0.0f, 255.0f));
						selLoc->props.set("colorBackground", (a < 255) ? fmt::format("#{:02X}{:02X}{:02X}{:02X}", r, g, b, a) : fmt::format("#{:02X}{:02X}{:02X}", r, g, b));
					}
					if (!bgHex.empty())
					{
						ImGui::SameLine();
						if (ImGui::SmallButton("Clear##Bg"))
							selLoc->props.remove("colorBackground");
					}

					renderPropertyTable("Location Properties", selLoc->props, true, false, true);
				}
				else if (editorSelection == EditorSelectionType::Pod && selectedPod)
				{
					ImGui::AlignTextToFramePadding();
					ImGui::Text("%s  Pod:", editorIcon(EditorIconInventory).c_str());
					ImGui::SameLine();
					char podNameBuf[128] = "";
					std::snprintf(podNameBuf, sizeof(podNameBuf), "%s", selectedPod->name.c_str());
					ImGui::SetNextItemWidth(180.0f);
					if (ImGui::InputText("##PodName", podNameBuf, sizeof(podNameBuf)))
					{
						std::string newName(podNameBuf);
						if (!newName.empty())
						{
							selectedPod->name = newName;
							selectedPod->props.set("name", newName);
						}
					}
					ImGui::TextDisabled("Slots: %d", selectedPod->getInventorySlotCount());

					std::string xAnchor = selectedPod->props.get("x", podAnchorX(selectedPod->corner));
					std::string yAnchor = selectedPod->props.get("y", podAnchorY(selectedPod->corner));
					f32 pos[2] = { xAnchor == "right" ? 1.0f : 0.0f, yAnchor == "bottom" ? 1.0f : 0.0f };
					f32 size[2] = { selectedPod->expandedWidth, selectedPod->expandedHeight };
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted("Pos(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##PodPos", pos, 0.02f, 0.0f, 1.0f, "%.2f"))
					{
						xAnchor = pos[0] >= 0.5f ? "right" : "left";
						yAnchor = pos[1] >= 0.5f ? "bottom" : "top";
						setPodCornerFromAnchors(*selectedPod, xAnchor, yAnchor);
						selectedPod->props.set("x", xAnchor);
						selectedPod->props.set("y", yAnchor);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")  Size(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##PodSize", size, 1.0f, 16.0f, 8192.0f, "%.1f"))
					{
						selectedPod->expandedWidth = size[0];
						selectedPod->expandedHeight = size[1];
						selectedPod->props.setFloat("width", selectedPod->expandedWidth);
						selectedPod->props.setFloat("height", selectedPod->expandedHeight);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")");

					ImGui::DragFloat("Icon Size", &selectedPod->iconSize, 1.0f, 8.0f, 512.0f);
					ImGui::DragFloat("Anim Duration", &selectedPod->animationDuration, 0.05f, 0.05f, 5.0f);
					ImGui::Checkbox("Expanded", &selectedPod->isExpanded);

					char glyphBuf[128] = "";
					std::snprintf(glyphBuf, sizeof(glyphBuf), "%s", selectedPod->glyphName.c_str());
					if (ImGui::InputText("Glyph", glyphBuf, sizeof(glyphBuf)))
					{
						selectedPod->glyphName = glyphBuf;
						selectedPod->props.set("glyph", selectedPod->glyphName);
					}

					char easingBuf[128] = "";
					std::snprintf(easingBuf, sizeof(easingBuf), "%s", selectedPod->easingName.c_str());
					if (ImGui::InputText("Easing", easingBuf, sizeof(easingBuf)))
					{
						selectedPod->easingName = easingBuf;
						selectedPod->easing = tweeny::easing::byName(selectedPod->easingName);
					}

					renderPropertyTable("Pod Properties", selectedPod->props, true, false, false);
				}
				else if (editorSelection == EditorSelectionType::PodGlyph && selectedPod && selectedPodSlot >= 0 && selectedPodSlot < (i32)selectedPod->slots.size())
				{
					Pod::Slot& rSlot = selectedPod->slots[(uindex)selectedPodSlot];
					ImGui::AlignTextToFramePadding();
					ImGui::Text("%s  Pod Glyph:", editorIcon(EditorIconActor).c_str());
					ImGui::SameLine();
					char glyphNameBuf[128] = "";
					std::snprintf(glyphNameBuf, sizeof(glyphNameBuf), "%s", rSlot.name.c_str());
					ImGui::SetNextItemWidth(180.0f);
					if (ImGui::InputText("##PodGlyphName", glyphNameBuf, sizeof(glyphNameBuf)))
					{
						rSlot.name = glyphNameBuf;
						rSlot.props.set("name", rSlot.name);
					}
					ImGui::SameLine();
					if (ImGui::Button("Delete Glyph"))
					{
						selectedPod->slots.erase(selectedPod->slots.begin() + selectedPodSlot);
						selectedPodSlot = -1;
						editorSelection = EditorSelectionType::Pod;
					}

					f32 pos[2] = { rSlot.bounds.x, rSlot.bounds.y };
					f32 size[2] = { rSlot.bounds.w, rSlot.bounds.h };
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted("Pos(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##PodGlyphPos", pos, 1.0f, 0.0f, 0.0f, "%.1f"))
					{
						rSlot.bounds.x = pos[0];
						rSlot.bounds.y = pos[1];
						rSlot.props.setFloat("x", rSlot.bounds.x);
						rSlot.props.setFloat("y", rSlot.bounds.y);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")  Size(");
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::SetNextItemWidth(150.0f);
					if (ImGui::DragFloat2("##PodGlyphSize", size, 1.0f, 8.0f, 2048.0f, "%.1f"))
					{
						rSlot.bounds.w = size[0];
						rSlot.bounds.h = size[1];
						rSlot.props.setFloat("w", rSlot.bounds.w);
						rSlot.props.setFloat("h", rSlot.bounds.h);
					}
					ImGui::SameLine(0.0f, 2.0f);
					ImGui::TextUnformatted(")");

					char glyphAssetBuf[128] = "";
					std::snprintf(glyphAssetBuf, sizeof(glyphAssetBuf), "%s", rSlot.glyphName.c_str());
					if (ImGui::InputText("Glyph", glyphAssetBuf, sizeof(glyphAssetBuf)))
					{
						rSlot.glyphName = glyphAssetBuf;
						rSlot.props.set("glyph", rSlot.glyphName);
					}

					renderPropertyTable("Pod Glyph Properties", rSlot.props, true, false, true);
				}
				else if (editorSelection == EditorSelectionType::World)
				{
					std::string worldName = rWorld.props.get("name", "World");
					ImGui::Text("%s  World: %s", editorIcon(EditorIconWorld).c_str(), worldName.c_str());
					renderPropertyTable("World Properties", rWorld.props, true, false);
				}
				else
				{
					ImGui::TextDisabled("Select a World, Location, Glyph, or Pod to inspect its properties.");
				}
			}
			ImGui::EndChild();
		}
		ImGui::End();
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

				Glyph::initCache(renderer, (assetsRoot / "_default" / "images").string());
				Glyph::setCacheGameAssetsRoot(assetsRoot.string());
				Glyph::setCacheCurrentGame(currentGame);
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
								observer_ptr<Glyph> rug = expectedStartup->findActor("glyphRug");
								observer_ptr<Glyph> key = expectedStartup->findActor("key-skeleton");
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
										observer_ptr<Glyph> table = expectedStartup->findActor("glyphTable");
										observer_ptr<Glyph> instructions = expectedStartup->findActor("glyphNoteInstructions");
										observer_ptr<Glyph> copyright = expectedStartup->findActor("copyright");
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
																	testLocation->addActor(std::move(pMouse));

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
																	testLocation->addActor(std::move(pScriptRunner));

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
																		testLocation->addActor(std::move(pLegacySyntaxRunner));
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
																			testLocation->addActor(std::move(pDoubleQuoteRunner));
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
																						std::cout << "[IconiQuest] Headless test passed: World currentLocation, moverelative, staged reveal, nested actors, and interpreter scripting are valid." << std::endl;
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
										if (world.worldOverview)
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
										bool hitPod = world.pickPodSlotAtPoint(pt, hitPodName, hitPodSlot);
										if (hitPod && world.canEditPod(hitPodName))
										{
											if (!world.editFocusLocked)
												world.lockEditFocusToPod(hitPodName);
											observer_ptr<Glyph> podActor = world.pickInventoryActorAtPoint(pt);
											world.selectedActor = podActor;
											world.selectedLocation = nullptr;
											world.clickedPodName = hitPodName;
											world.clickedPodSlot = hitPodSlot;
										}
										else if (world.canEditWorld())
										{
											if (!world.editFocusLocked)
												world.lockEditFocusToWorld();
											world.clickedPodName.clear();
											world.clickedPodSlot = -1;
											world.selectedActor = world.pickActorAtPoint(pt);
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
								if (debugVisible && editorEditMode && world.worldOverview && world.canEditWorld())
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
											for (usize i = locs.size(); i > 0 && !hitLoc; --i)
											{
												if (locs[i - 1] && locs[i - 1]->getBounds().contains(worldPt))
												{
													hitLoc = locs[i - 1].get();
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
								else if (debugVisible && editorEditMode)
								{
									if (leftButtonPressed && !leftButtonWasPressed)
									{
										bool hasPodSlotSelection = !world.clickedPodName.empty() && world.clickedPodSlot >= 0;
										editorResizeCorner = -1;
										if (world.selectedActor)
										{
											if (world.isItemInInventory(world.selectedActor))
											{
												f32Rectangle slotScreenBounds;
												if (world.getInventoryActorScreenBounds(world.selectedActor, slotScreenBounds))
													editorResizeCorner = hitTestResizeCornerScreen(slotScreenBounds, { currMouseX, currMouseY }, editorResizeAnchorWorld);
											}
											else
												editorResizeCorner = hitTestResizeCorner(world.getCamera(), world.selectedActor->getBounds(), { currMouseX, currMouseY }, editorResizeAnchorWorld);
										}
										else if (hasPodSlotSelection)
										{
											f32Rectangle slotScreenBounds;
											if (world.getPodSlotScreenBounds(world.clickedPodName, world.clickedPodSlot, slotScreenBounds))
												editorResizeCorner = hitTestResizeCornerScreen(slotScreenBounds, { currMouseX, currMouseY }, editorResizeAnchorWorld);
										}

										if (editorResizeCorner < 0)
										{
											std::string hitPodName;
											i32 hitPodSlot = -1;
											bool hitPod = world.pickPodSlotAtPoint({ currMouseX, currMouseY }, hitPodName, hitPodSlot);
											if (hitPod && world.canEditPod(hitPodName))
											{
												if (!world.editFocusLocked)
													world.lockEditFocusToPod(hitPodName);
												observer_ptr<Glyph> podActor = world.pickInventoryActorAtPoint({ currMouseX, currMouseY });
												world.selectedActor = podActor;
												world.selectedLocation = nullptr;
												world.clickedPodName = hitPodName;
												world.clickedPodSlot = hitPodSlot;
												editorDragging = true;
												editorDragOffset = f32Point(0.0f, 0.0f);
											}
											else if (world.canEditWorld())
											{
												if (!world.editFocusLocked)
													world.lockEditFocusToWorld();
												world.clickedPodName.clear();
												world.clickedPodSlot = -1;
												world.selectedActor = world.pickActorAtPoint({ currMouseX, currMouseY });
												if (world.selectedActor)
												{
													if (!world.isItemInInventory(world.selectedActor))
													{
														f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
														editorDragOffset = world.selectedActor->getWorldPos() - worldPt;
													}
													else
													{
														editorDragOffset = f32Point(0.0f, 0.0f);
													}
													editorDragging = true;
												}
											}
										}
									}
									else if (leftButtonPressed && editorResizeCorner >= 0 && (world.selectedActor || (!world.clickedPodName.empty() && world.clickedPodSlot >= 0)))
									{
										bool shiftHeld = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
										if (world.selectedActor && world.isItemInInventory(world.selectedActor))
										{
											f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, { currMouseX, currMouseY }, shiftHeld, 8.0f);
											world.resizeInventoryActorFromScreenRect(world.selectedActor, resized);
										}
										else if (world.selectedActor)
										{
											f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
											f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, worldPt, shiftHeld, 8.0f);
											world.selectedActor->setSize(resized.w, resized.h);
											world.selectedActor->setWorldPos(resized.center());
										}
										else if (!world.clickedPodName.empty() && world.clickedPodSlot >= 0)
										{
											f32Rectangle resized = computeResizedBounds(editorResizeAnchorWorld, { currMouseX, currMouseY }, shiftHeld, 8.0f);
											world.resizePodSlotFromScreenRect(world.clickedPodName, world.clickedPodSlot, resized);
										}
									}
									else if (leftButtonPressed && editorDragging && (world.selectedActor || (!world.clickedPodName.empty() && world.clickedPodSlot >= 0)))
									{
										if (world.selectedActor && world.isItemInInventory(world.selectedActor))
										{
											f32Point delta(currMouseX - prevMouseX, currMouseY - prevMouseY);
											world.moveInventoryActorByScreenDelta(world.selectedActor, delta);
										}
										else if (world.selectedActor)
										{
											f32Point worldPt = world.getCamera().screenToWorld({ currMouseX, currMouseY });
											world.selectedActor->setWorldPos(worldPt + editorDragOffset);
										}
										else if (!world.clickedPodName.empty() && world.clickedPodSlot >= 0)
										{
											f32Point delta(currMouseX - prevMouseX, currMouseY - prevMouseY);
											world.movePodSlotByScreenDelta(world.clickedPodName, world.clickedPodSlot, delta);
										}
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

							std::string currentWindowTitle = buildWindowTitle(world);
							if (currentWindowTitle != lastWindowTitle)
							{
								lastWindowTitle = currentWindowTitle;
								SDL_SetWindowTitle(window, lastWindowTitle.c_str());
							}

							world.render(renderer);
							if (debugVisible)
								world.renderEditFocusMask(renderer, editorEditMode);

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
								renderDebugWindow(world, debugVisible, editorWin, editorEditMode);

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
								renderDebugWindow(world, debugVisible, editorWin, editorEditMode);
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
				Glyph::shutdownCache();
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
