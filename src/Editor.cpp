#include "pch.hpp"

#include "iqh.hpp"

namespace
{
	constexpr u32 EditorIconWorld = 0xF0AC;
	constexpr u32 EditorIconLocation = 0xF3C5;
	constexpr u32 EditorIconGlyph = 0xF1B2;
	constexpr u32 EditorIconInventory = 0xF5D4;

	std::string capitalizeFirst(std::string value)
	{
		if (!value.empty())
			value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
		return value;
	}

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

	void renderGlyphNode(observer_ptr<Glyph> pGlyph, observer_ptr<Glyph>& rSelectedGlyph, PendingReparent& rPendingReparent)
	{
		if (pGlyph)
		{
			std::string label = editorIcon(EditorIconGlyph) + " " + pGlyph->getName();
			if (pGlyph->isHidden())
				label += " [hidden]";

			ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
			if (pGlyph->getChildren().empty())
				flags |= ImGuiTreeNodeFlags_Leaf;
			if (rSelectedGlyph == pGlyph)
				flags |= ImGuiTreeNodeFlags_Selected;

			bool open = ImGui::TreeNodeEx(pGlyph.get(), flags, "%s", label.c_str());
			if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
				rSelectedGlyph = pGlyph;

			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				Glyph* rawPtr = pGlyph.get();
				ImGui::SetDragDropPayload("IQ_GLYPH_PTR", &rawPtr, sizeof(Glyph*));
				ImGui::Text("Move %s", pGlyph->getName().c_str());
				ImGui::EndDragDropSource();
			}

			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_GLYPH_PTR"))
				{
					Glyph* dropped = *static_cast<Glyph* const*>(payload->Data);
					if (dropped && dropped != pGlyph.get())
					{
						rPendingReparent.child = dropped;
						rPendingReparent.newParent = pGlyph;
						rPendingReparent.active = true;
					}
				}
				ImGui::EndDragDropTarget();
			}

			if (open)
			{
				for (const auto& pChild : pGlyph->getChildren())
					renderGlyphNode(observer_ptr<Glyph>(pChild.get()), rSelectedGlyph, rPendingReparent);

				ImGui::TreePop();
			}
		}
	}

	std::string generateUniqueGlyphName(const Location& rLocation, const std::string& rBase = "glyph")
	{
		std::string retVal = rBase + "_new";
		bool found = false;
		for (i32 i = 1; i < 10000 && !found; ++i)
		{
			std::string candidate = fmt::format("{}_{}", rBase, i);
			if (!rLocation.findGlyph(candidate))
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

} // namespace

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

void loadEditorFonts(const std::filesystem::path& rAssetsRoot)
{
	ImGuiIO& rIo = ImGui::GetIO();
	std::filesystem::path uiFontPath = rAssetsRoot.parent_path() / "lib" / "imgui" / "misc" / "fonts" / "Roboto-Medium.ttf";
	if (!std::filesystem::exists(uiFontPath) || !rIo.Fonts->AddFontFromFileTTF(uiFontPath.string().c_str(), 16.0f))
		rIo.Fonts->AddFontDefaultVector();

	std::filesystem::path iconFontPath = rAssetsRoot / "_default" / "fonts" / "FontAwesome-Regular.otf";

	static const ImWchar iconRanges[] = {
		static_cast<ImWchar>(EditorIconWorld), static_cast<ImWchar>(EditorIconWorld),
		static_cast<ImWchar>(EditorIconGlyph), static_cast<ImWchar>(EditorIconGlyph),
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

bool EditorWindowState::open()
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
				loadEditorFonts(assetsRoot);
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

void EditorWindowState::close()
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

void renderDebugWindow(World& rWorld, EditorState& rEditor, bool& rVisible, EditorWindowState& rEditorWin, bool& rEditorEditMode)
{
	EditorSelectionType& editorSelection = rEditor.selectionType;
	observer_ptr<Pod>& selectedPod = rEditor.selectedPod;
	i32& selectedPodSlot = rEditor.selectedPodSlot;
	std::string& selectedPodLabel = rEditor.selectedPodLabel;

	observer_ptr<Glyph>& selectedGlyph = rEditor.selectedGlyph;
	if (selectedGlyph)
	{
		editorSelection = EditorSelectionType::Glyph;
		selectedPod = nullptr;
		selectedPodSlot = -1;
	}
	else if (rEditor.selectedLocation)
	{
		editorSelection = EditorSelectionType::Location;
		selectedPod = nullptr;
		selectedPodSlot = -1;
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
		if (ImGui::Button(rEditor.worldOverview ? "Back to Location" : "World Overview"))
		{
			rEditor.worldOverview = !rEditor.worldOverview;
			if (rEditor.worldOverview)
			{
				rEditor.selectedGlyph = nullptr;
				rEditor.selectedLocation = pLocation;
				rWorld.getCamera().frameRect(rWorld.computeWorldBounds(), 0.25f, "cubicOut");
			}
			else
			{
				rEditor.selectedLocation = nullptr;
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
				rEditor.clearEditFocus();
				selectedGlyph = nullptr;
				rEditor.selectedLocation = nullptr;
				selectedPod = nullptr;
				selectedPodSlot = -1;
				editorSelection = EditorSelectionType::None;
				if (rEditor.worldOverview)
				{
					rEditor.worldOverview = false;
					if (pLocation)
						rWorld.getCamera().frameRect(pLocation->getBounds(), 0.25f, "cubicOut");
				}
			}
			else
			{
				rEditor.clearEditFocus();
				const auto& rPods = rWorld.getPods();
				for (uindex podIndex = 0; (podIndex < rPods.size()) && !rEditor.editFocusLocked; ++podIndex)
				{
					if (rPods[podIndex])
					{
						const Pod& rPod = *rPods[podIndex];
						if (rPod.definedInMap && rPod.isExpanded)
						{
							rEditor.lockEditFocusToPod(rPod.name);
						}
					}
				}
			}
		}

		std::string worldHeader = editorIcon(EditorIconWorld) + "  World";
		if (ImGui::CollapsingHeader(worldHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
		{
			bool worldSelected = (editorSelection == EditorSelectionType::World && !selectedGlyph && !rEditor.selectedLocation);
			if (ImGui::Selectable("World Properties", worldSelected))
			{
				selectedGlyph = nullptr;
				rEditor.selectedLocation = nullptr;
				selectedPod = nullptr;
				selectedPodSlot = -1;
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
					selectedGlyph = nullptr;
					if (rEditor.worldOverview)
					{
						rEditor.selectedLocation = rWorld.findLocation(locName);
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
			observer_ptr<Glyph> pendingMoveGlyph = nullptr;
			observer_ptr<Location> pendingMoveTargetLoc = nullptr;

			for (const auto& pLoc : rWorld.getLocations())
			{
				if (pLoc)
				{
					bool isCurrent = (pLoc.get() == pLocation.get());
					std::string locLabel = fmt::format("{} {} ({})", editorIcon(EditorIconLocation), pLoc->getName(), pLoc->getAllGlyphs().size());
					if (isCurrent)
						locLabel += " [current]";

					ImGuiTreeNodeFlags locFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
					if (isCurrent)
						locFlags |= ImGuiTreeNodeFlags_Selected | ImGuiTreeNodeFlags_DefaultOpen;

					bool locOpen = ImGui::TreeNodeEx(pLoc.get(), locFlags, "%s", locLabel.c_str());
					if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
					{
						selectedGlyph = nullptr;
						selectedPod = nullptr;
						selectedPodSlot = -1;
						rEditor.selectedLocation = pLoc.get();
						editorSelection = EditorSelectionType::Location;
						if (!isCurrent && !rEditor.worldOverview)
						{
							rWorld.changeLocation(pLoc->getName(), 0.25f, "cubicOut");
							pLocation = rWorld.getCurrentLocation();
						}
					}

					if (ImGui::BeginDragDropTarget())
					{
						if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_GLYPH_PTR"))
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
									pendingMoveGlyph = dropped;
									pendingMoveTargetLoc = pLoc.get();
								}
							}
						}
						ImGui::EndDragDropTarget();
					}

					if (locOpen)
					{
						ImGui::PushID(pLoc.get());
						static char newGlyphName[128] = "";
						f32 availW = ImGui::GetContentRegionAvail().x;
						f32 spacing = ImGui::GetStyle().ItemSpacing.x;
						f32 buttonW = ImGui::CalcTextSize("+ Add Glyph").x + ImGui::GetStyle().FramePadding.x * 2.0f;
						f32 nameW = std::max(140.0f * ImGui::GetIO().FontGlobalScale, availW - buttonW - spacing);

						ImGui::SetNextItemWidth(nameW);
						ImGui::InputTextWithHint("##newGlyphName", "New glyph name", newGlyphName, sizeof(newGlyphName));
						ImGui::SameLine();
						if (ImGui::Button("+ Add Glyph"))
						{
							std::string nameGlyph = newGlyphName[0] != '\0' ? std::string(newGlyphName) : generateUniqueGlyphName(*pLoc);
							if (!pLoc->findGlyph(nameGlyph))
							{
								bool addAsChild = (selectedGlyph && selectedGlyph->getLocation() == pLoc.get());
								f32Point localPos = addAsChild ? f32Point(40.0f, 40.0f) : f32Point(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
								auto pNewGlyph = std::make_unique<Glyph>(nameGlyph, pLoc.get(), localPos, f32Size(64.0f, 64.0f));
								pNewGlyph->props.setOrg("glyph", "glyphMouse");
								observer_ptr<Glyph> pAdded = pNewGlyph.get();
								if (addAsChild)
									selectedGlyph->addChild(std::move(pNewGlyph));
								else
									pLoc->addGlyph(std::move(pNewGlyph));
								selectedGlyph = pAdded;
								newGlyphName[0] = '\0';
							}
						}

						for (const auto& pGlyph : pLoc->getGlyphs())
							renderGlyphNode(observer_ptr<Glyph>(pGlyph.get()), selectedGlyph, pendingReparent);

						if (pendingReparent.active && !pendingReparentLoc && pendingReparent.child && pendingReparent.child->getLocation() == pLoc.get())
							pendingReparentLoc = pLoc.get();

						ImGui::PopID();
						ImGui::TreePop();
					}
				}
			}

			if (pendingReparent.active && pendingReparent.child && pendingReparentLoc)
				pendingReparentLoc->reparentGlyph(pendingReparent.child, pendingReparent.newParent);
			else if (pendingMoveGlyph && pendingMoveTargetLoc)
			{
				f32Point localOffset(pendingMoveTargetLoc->getBounds().w * 0.5f, pendingMoveTargetLoc->getBounds().h * 0.5f);
				pendingMoveTargetLoc->takeGlyph(pendingMoveGlyph);
				pendingMoveGlyph->setPos(localOffset);
			}
		}

		if (ImGui::CollapsingHeader("Pods", ImGuiTreeNodeFlags_DefaultOpen))
		{
			auto& rPods = rWorld.getPods();
			for (uindex podIndex = 0; podIndex < rPods.size(); ++podIndex)
			{
				Pod& rPod = *rPods[podIndex];
				if (rPod.definedInMap)
				{
					std::string podName = rPod.name.empty() ? ("Pod " + std::to_string((int)podIndex + 1)) : capitalizeFirst(rPod.name);
					std::string podLabel = editorIcon(EditorIconInventory) + " " + podName + " (" + std::to_string(rPod.glyphs.size()) + ")";
					ImGuiTreeNodeFlags podFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
					if (editorSelection == EditorSelectionType::Pod && selectedPod == &rPod && selectedPodSlot < 0)
						podFlags |= ImGuiTreeNodeFlags_Selected;
					bool podOpen = ImGui::TreeNodeEx(&rPod, podFlags, "%s", podLabel.c_str());
					if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
					{
						selectedGlyph = nullptr;
						rEditor.selectedLocation = nullptr;
						selectedPod = &rPod;
						selectedPodSlot = -1;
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
							std::string sName = newPodGlyphName[0] != '\0' ? std::string(newPodGlyphName) : fmt::format("glyph_{}", (int)rPod.glyphs.size() + 1);
							f32 sx = 38.0f + (f32)(rPod.glyphs.size() % 4) * 56.0f;
							f32 sy = 38.0f + (f32)(rPod.glyphs.size() / 4.0f) * 56.0f;
							auto pSlot = std::make_unique<Glyph>(sName, &rPod, f32Point(sx, sy), f32Size(44.0f, 44.0f));
							pSlot->props.setOrg("name", sName);
							pSlot->props.setOrg("glyph", "glyphMouse");
							rPod.addGlyph(std::move(pSlot));
							selectedGlyph = nullptr;
							rEditor.selectedLocation = nullptr;
							selectedPod = &rPod;
							selectedPodSlot = (i32)rPod.glyphs.size() - 1;
							selectedPodLabel = podName + " Pod";
							editorSelection = EditorSelectionType::PodGlyph;
							newPodGlyphName[0] = '\0';
						}

						for (uindex slotIndex = 0; slotIndex < rPod.glyphs.size(); ++slotIndex)
						{
							const auto& pSlot = rPod.glyphs[slotIndex];
							std::string slotName = (!pSlot || pSlot->getName().empty()) ? fmt::format("glyph_{}", (int)slotIndex + 1) : pSlot->getName();
							std::string slotLabel = editorIcon(EditorIconGlyph) + " " + slotName;
							bool selected = editorSelection == EditorSelectionType::PodGlyph && selectedPod == &rPod && selectedPodSlot == (i32)slotIndex;
							observer_ptr<Glyph> pAcceptedGlyph = (pSlot && !pSlot->getChildren().empty()) ? pSlot->getChildren().back().get() : nullptr;
							bool hasChild = pAcceptedGlyph != nullptr;
							ImGuiTreeNodeFlags slotFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
							if (selected)
								slotFlags |= ImGuiTreeNodeFlags_Selected;
							if (!hasChild)
								slotFlags |= ImGuiTreeNodeFlags_Leaf;
							bool slotOpen = ImGui::TreeNodeEx((void*)(pSlot.get()), slotFlags, "%s", slotLabel.c_str());
							if (ImGui::BeginDragDropTarget())
							{
								if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IQ_GLYPH_PTR"))
								{
									Glyph* dropped = *static_cast<Glyph* const*>(payload->Data);
									(void)dropped;
								}
								ImGui::EndDragDropTarget();
							}
							if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
							{
								selectedGlyph = nullptr;
								rEditor.selectedLocation = nullptr;
								selectedPod = &rPod;
								selectedPodSlot = (i32)slotIndex;
								selectedPodLabel = podName + " Pod";
								editorSelection = EditorSelectionType::PodGlyph;
							}
							if (slotOpen)
							{
								if (hasChild)
								{
									std::string childLabel = editorIcon(EditorIconGlyph) + " " + pAcceptedGlyph->getName();
									bool childSelected = (selectedGlyph == pAcceptedGlyph);
									ImGui::Indent();
									if (ImGui::Selectable(childLabel.c_str(), childSelected))
									{
										selectedGlyph = pAcceptedGlyph;
										rEditor.selectedLocation = nullptr;
										selectedPod = nullptr;
										selectedPodSlot = -1;
										editorSelection = EditorSelectionType::Glyph;
									}
									if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
									{
										Glyph* rawPtr = pAcceptedGlyph.get();
										ImGui::SetDragDropPayload("IQ_GLYPH_PTR", &rawPtr, sizeof(Glyph*));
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
			if (selectedGlyph)
			{
				ImGui::AlignTextToFramePadding();
				ImGui::Text("%s  Glyph:", editorIcon(EditorIconGlyph).c_str());
				ImGui::SameLine();
				char nameBufGlyph[128] = "";
				std::snprintf(nameBufGlyph, sizeof(nameBufGlyph), "%s", selectedGlyph->getName().c_str());
				ImGui::SetNextItemWidth(160.0f);
				if (ImGui::InputText("##GlyphName", nameBufGlyph, sizeof(nameBufGlyph)))
				{
					std::string newName(nameBufGlyph);
					if (!newName.empty())
						selectedGlyph->setName(newName);
				}
				ImGui::SameLine();
				if (ImGui::Button("Delete Glyph"))
				{
					AnimationManager::instance().clear();
					if (rWorld.clickedGlyph == selectedGlyph)
						rWorld.clickedGlyph = nullptr;
					if (rWorld.glyphBeingDragged == selectedGlyph)
						rWorld.glyphBeingDragged = nullptr;
					if (rWorld.noteAnchorGlyph == selectedGlyph)
						rWorld.noteAnchorGlyph = nullptr;
					observer_ptr<GlyphContainer> pGlyphLoc = selectedGlyph->getLocation();
					if (pGlyphLoc)
						pGlyphLoc->removeGlyph(selectedGlyph);
					selectedGlyph = nullptr;
					editorSelection = EditorSelectionType::None;
				}
				if (selectedGlyph)
					ImGui::TextDisabled("ID: %s", selectedGlyph->getId().c_str());

				if (selectedGlyph)
				{
					observer_ptr<GlyphContainer> pGlyphLoc = selectedGlyph->getLocation();
					if (pGlyphLoc)
					{
						observer_ptr<Glyph> currParent = selectedGlyph->getParent();
						std::string parentName = currParent ? currParent->getName() : "(Location Root)";
						if (ImGui::BeginCombo("Parent", parentName.c_str()))
						{
							if (ImGui::Selectable("(Location Root)", !currParent))
								pGlyphLoc->reparentGlyph(selectedGlyph, nullptr);

							for (observer_ptr<Glyph> candidate : pGlyphLoc->getAllGlyphs())
							{
								if (candidate && candidate != selectedGlyph && !candidate->isDescendantOf(selectedGlyph))
								{
									bool isSelected = (currParent == candidate);
									if (ImGui::Selectable(candidate->getName().c_str(), isSelected))
										pGlyphLoc->reparentGlyph(selectedGlyph, candidate);
								}
							}
							ImGui::EndCombo();
						}
					}

					if (ImGui::BeginCombo("Move to Location", selectedGlyph->getLocation() ? selectedGlyph->getLocation()->getName().c_str() : "(none)"))
					{
						for (const auto& pLoc : rWorld.getLocations())
						{
							if (pLoc)
							{
								bool isCurrent = (selectedGlyph->getLocation() == pLoc.get());
								if (ImGui::Selectable(pLoc->getName().c_str(), isCurrent) && !isCurrent)
								{
									f32Point localOffset(pLoc->getBounds().w * 0.5f, pLoc->getBounds().h * 0.5f);
									pLoc->takeGlyph(selectedGlyph);
									selectedGlyph->setPos(localOffset);
								}
							}
						}
						ImGui::EndCombo();
					}

					f32Point pos = selectedGlyph->getPos();
					f32Point worldPos = selectedGlyph->getWorldPos();
					f32 size[2] = { selectedGlyph->getWidth(), selectedGlyph->getHeight() };
					f32 numW = ImGui::CalcTextSize("9999.9").x + ImGui::GetStyle().FramePadding.x * 2.0f + 4.0f;

					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted("Pos(");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphPosX", &pos.x, 1.0f, 0.0f, 0.0f, "%.1f"))
						selectedGlyph->setPos(pos);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(",");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphPosY", &pos.y, 1.0f, 0.0f, 0.0f, "%.1f"))
						selectedGlyph->setPos(pos);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(") Size(");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphSizeW", &size[0], 1.0f, 1.0f, 4096.0f, "%.1f"))
						selectedGlyph->setSize(size[0], size[1]);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(",");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphSizeH", &size[1], 1.0f, 1.0f, 4096.0f, "%.1f"))
						selectedGlyph->setSize(size[0], size[1]);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(")");

					std::string tintHex = selectedGlyph->props.get("tint");
					Color tintColor = tintHex.empty() ? Color(255, 255, 255, 255) : Color::fromHex(tintHex);
					f32 tintRgba[4] = { tintColor.r / 255.0f, tintColor.g / 255.0f, tintColor.b / 255.0f, tintColor.a / 255.0f };
					if (ImGui::ColorEdit4("Tint", tintRgba, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar))
					{
						u8 r = static_cast<u8>(std::clamp(tintRgba[0] * 255.0f, 0.0f, 255.0f));
						u8 g = static_cast<u8>(std::clamp(tintRgba[1] * 255.0f, 0.0f, 255.0f));
						u8 b = static_cast<u8>(std::clamp(tintRgba[2] * 255.0f, 0.0f, 255.0f));
						u8 a = static_cast<u8>(std::clamp(tintRgba[3] * 255.0f, 0.0f, 255.0f));
						selectedGlyph->props.set("tint", (a < 255) ? fmt::format("#{:02X}{:02X}{:02X}{:02X}", r, g, b, a) : fmt::format("#{:02X}{:02X}{:02X}", r, g, b));
					}
					if (!tintHex.empty())
					{
						ImGui::SameLine();
						if (ImGui::SmallButton("Clear##Tint"))
							selectedGlyph->props.remove("tint");
					}
					ImGui::SameLine();
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted("World Pos(");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphWorldPosX", &worldPos.x, 1.0f, 0.0f, 0.0f, "%.1f"))
						selectedGlyph->setWorldPos(worldPos);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(",");
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::SetNextItemWidth(numW);
					if (ImGui::DragFloat("##GlyphWorldPosY", &worldPos.y, 1.0f, 0.0f, 0.0f, "%.1f"))
						selectedGlyph->setWorldPos(worldPos);
					ImGui::SameLine(0.0f, 0.0f);
					ImGui::TextUnformatted(")");

					renderPropertyTable("Glyph Properties", selectedGlyph->props, true, false, true);
				}
			}
			else if (rEditor.selectedLocation)
			{
				observer_ptr<Location> selLoc = rEditor.selectedLocation;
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
					selLoc->props.setFloat("width", bounds.w);
					selLoc->props.setFloat("height", bounds.h);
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
				ImGui::TextDisabled("Glyphs: %zu", selectedPod->glyphs.size());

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
			else if (editorSelection == EditorSelectionType::PodGlyph && selectedPod && selectedPodSlot >= 0 && selectedPodSlot < (i32)selectedPod->glyphs.size() && selectedPod->glyphs[(uindex)selectedPodSlot])
			{
				Glyph& rSlot = *selectedPod->glyphs[(uindex)selectedPodSlot];
				ImGui::AlignTextToFramePadding();
				ImGui::Text("%s  Pod Glyph:", editorIcon(EditorIconGlyph).c_str());
				ImGui::SameLine();
				char glyphNameBuf[128] = "";
				std::snprintf(glyphNameBuf, sizeof(glyphNameBuf), "%s", rSlot.getName().c_str());
				ImGui::SetNextItemWidth(180.0f);
				if (ImGui::InputText("##PodGlyphName", glyphNameBuf, sizeof(glyphNameBuf)))
				{
					rSlot.setName(glyphNameBuf);
					rSlot.props.set("name", glyphNameBuf);
				}
				ImGui::SameLine();
				if (ImGui::Button("Delete Glyph"))
				{
					selectedPod->glyphs.erase(selectedPod->glyphs.begin() + selectedPodSlot);
					selectedPodSlot = -1;
					editorSelection = EditorSelectionType::Pod;
				}

				f32Point slotPos = rSlot.getPos();
				f32 pos[2] = { slotPos.x, slotPos.y };
				f32 size[2] = { rSlot.getWidth(), rSlot.getHeight() };
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Pos(");
				ImGui::SameLine(0.0f, 2.0f);
				ImGui::SetNextItemWidth(150.0f);
				if (ImGui::DragFloat2("##PodGlyphPos", pos, 1.0f, 0.0f, 0.0f, "%.1f"))
				{
					rSlot.setPos({ pos[0], pos[1] });
				}
				ImGui::SameLine(0.0f, 2.0f);
				ImGui::TextUnformatted(")  Size(");
				ImGui::SameLine(0.0f, 2.0f);
				ImGui::SetNextItemWidth(150.0f);
				if (ImGui::DragFloat2("##PodGlyphSize", size, 1.0f, 8.0f, 2048.0f, "%.1f"))
				{
					rSlot.setSize(size[0], size[1]);
				}
				ImGui::SameLine(0.0f, 2.0f);
				ImGui::TextUnformatted(")");

				char glyphAssetBuf[128] = "";
				std::snprintf(glyphAssetBuf, sizeof(glyphAssetBuf), "%s", rSlot.props.get("glyph").c_str());
				if (ImGui::InputText("Glyph", glyphAssetBuf, sizeof(glyphAssetBuf)))
				{
					rSlot.props.set("glyph", glyphAssetBuf);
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
