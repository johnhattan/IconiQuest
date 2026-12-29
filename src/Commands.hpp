#pragma once
/*
 * Commands
 *
 * Tilde-BASIC script interpreter and command registry.  CommandRegistry
 * parses and executes single-line or semicolon-delimited scripts (including
 * conditionals, property assignments, and object-targeted commands) against
 * a CommandContext bound to World and the invoking Glyph.
 *
 * formatCode() and unformatCode() convert between single-line stored scripts
 * and multi-line indented BASIC for the tilde-editor.
 */

#include "pch.hpp"

#include "iqfwd.hpp"

std::string formatCode(const std::string& rScript);
std::string unformatCode(const std::string& rScript);

struct CommandContext
{
	World& world;
	observer_ptr<Glyph> pGlyph = nullptr;
	observer_ptr<GlyphContainer> pLocation = nullptr;
	std::vector<std::string> args;
	std::unordered_map<std::string, std::string> kwargs;
	i32 numTaps = 1;
	observer_ptr<Glyph> pDroppedGlyph = nullptr;

	std::string get(const std::string& rKey, const std::string& rDefault = "") const
	{
		std::string retVal = rDefault;
		auto it = kwargs.find(rKey);
		if (it != kwargs.end())
			retVal = it->second;
		return retVal;
	}

	f32 getFloat(const std::string& rKey, f32 defaultVal = 0.0f) const
	{
		f32 retVal = defaultVal;
		auto it = kwargs.find(rKey);
		if (it != kwargs.end() && !it->second.empty())
			retVal = std::stof(it->second);
		return retVal;
	}
};

using CommandFunc = std::function<bool(CommandContext&)>;

struct CommandRegistry
{
	static CommandRegistry& instance();

	void registerCommand(const std::string& rName, CommandFunc fn);
	bool hasCommand(const std::string& rName) const;
	bool execute(const std::string& rCommandLine, World& rWorld, observer_ptr<Glyph> pGlyph, observer_ptr<GlyphContainer> pLocation = nullptr, i32 numTaps = 1, observer_ptr<Glyph> pDroppedGlyph = nullptr) const;
	bool execute(const std::string& rCommandLine, World& rWorld, Glyph& rGlyph, i32 numTaps = 1, observer_ptr<Glyph> pDroppedGlyph = nullptr) const;
	void registerDefaultCommands();

private:
	CommandRegistry() = default;
	std::unordered_map<std::string, CommandFunc> commands;
};
