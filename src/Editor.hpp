#pragma once
/*
 * Editor
 *
 * Runtime editor state, preferences, pop-out window lifecycle, and ImGui
 * inspector/hierarchy UI for the tilde (~) editor.
 */

#include "pch.hpp"

#include "iqfwd.hpp"

enum class EditFocus
{
	None,
	World,
	Pod
};

enum class EditorSelectionType
{
	None,
	World,
	Location,
	Glyph,
	Pod,
	PodGlyph
};

struct EditorState
{
	observer_ptr<Glyph> selectedGlyph;
	observer_ptr<Location> selectedLocation;
	observer_ptr<Pod> selectedPod;
	i32 selectedPodSlot = -1;
	std::string selectedPodLabel;
	EditorSelectionType selectionType = EditorSelectionType::None;

	bool worldOverview = false;
	EditFocus editFocus = EditFocus::None;
	bool editFocusLocked = false;
	std::string editFocusedPodName;
	u64 worldGeneration = 0;

	void clearSelection()
	{
		selectedGlyph = nullptr;
		selectedLocation = nullptr;
		selectedPod = nullptr;
		selectedPodSlot = -1;
		selectedPodLabel.clear();
		selectionType = EditorSelectionType::None;
	}

	void clearEditFocus()
	{
		editFocus = EditFocus::None;
		editFocusLocked = false;
		editFocusedPodName.clear();
	}

	void lockEditFocusToWorld()
	{
		editFocus = EditFocus::World;
		editFocusLocked = true;
		editFocusedPodName.clear();
	}

	void lockEditFocusToPod(const std::string& rPodName)
	{
		editFocus = EditFocus::Pod;
		editFocusLocked = true;
		editFocusedPodName = rPodName;
	}

	bool canEditWorld() const
	{
		bool retVal = true;
		if (editFocusLocked)
			retVal = (editFocus != EditFocus::Pod);
		return retVal;
	}

	bool canEditPod(const std::string& rPodName) const
	{
		bool retVal = true;
		if (editFocusLocked)
		{
			retVal = (editFocus == EditFocus::Pod);
			if (retVal && !editFocusedPodName.empty())
			{
				std::string wanted = editFocusedPodName;
				std::string have = rPodName;
				for (char& rChar : wanted)
					rChar = (char)std::tolower((unsigned char)rChar);
				for (char& rChar : have)
					rChar = (char)std::tolower((unsigned char)rChar);
				retVal = (wanted == have);
			}
		}
		return retVal;
	}
};

struct EditorPrefs
{
	bool poppedOut = false;
	f32 winX = -1.0f;
	f32 winY = -1.0f;
	f32 winW = 540.0f;
	f32 winH = 540.0f;
	f32 propsWidth = 280.0f;
	f32 popoutWinX = -1.0f;
	f32 popoutWinY = -1.0f;
	f32 popoutWinW = 560.0f;
	f32 popoutWinH = 720.0f;
};

struct EditorWindowState
{
	bool poppedOut = false;
	bool preferPoppedOut = false;
	bool toggleRequested = false;
	f32 popoutWinX = -1.0f;
	f32 popoutWinY = -1.0f;
	f32 popoutWinW = 560.0f;
	f32 popoutWinH = 720.0f;
	std::filesystem::path assetsRoot;
	SDL_Window* pWindow = nullptr;
	SDL_Renderer* pRenderer = nullptr;
	ImGuiContext* pContext = nullptr;
	f32 appliedDpiScale = 1.0f;

	bool open();
	void close();
};

f32 resolveDpiScale(SDL_Window* pWindow, SDL_Renderer* pRenderer);
void loadEditorFonts(const std::filesystem::path& rAssetsRoot);
void applyImGuiDpiScale(f32 dpiScale, f32& rAppliedScale);

EditorPrefs loadEditorPrefs();
void saveEditorPrefs(const EditorPrefs& rPrefs);
void saveEditorPopOutPref(bool poppedOut);

i32 hitTestResizeCorner(const Camera& rCamera, const f32Rectangle& rWorldBounds, const f32Point& rMousePt, f32Point& rOutAnchorWorld);
i32 hitTestResizeCornerScreen(const f32Rectangle& rScreenBounds, const f32Point& rMousePt, f32Point& rOutAnchorScreen);
f32Rectangle computeResizedBounds(const f32Point& rAnchorWorld, const f32Point& rMouseWorld, bool squareLock, f32 minSize);

void renderDebugWindow(World& rWorld, EditorState& rEditor, bool& rVisible, EditorWindowState& rEditorWin, bool& rEditorEditMode);
