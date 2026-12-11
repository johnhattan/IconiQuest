#pragma once
#include "pch.hpp"

struct World;
class Glyph;

std::string formatCode(const std::string& rScript);
std::string unformatCode(const std::string& rScript);

struct CommandContext
{
	World& world;
	Glyph& actor;
	std::vector<std::string> args;
	std::unordered_map<std::string, std::string> kwargs;
	i32 numTaps = 1;
	observer_ptr<Glyph> pDroppedActor = nullptr;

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

class CommandRegistry
{
public:
	static CommandRegistry& instance();

	void registerCommand(const std::string& rName, CommandFunc fn);
	bool hasCommand(const std::string& rName) const;
	bool execute(const std::string& rCommandLine, World& rWorld, Glyph& rActor, i32 numTaps = 1, observer_ptr<Glyph> pDroppedActor = nullptr) const;
	void registerDefaultCommands();

private:
	CommandRegistry() = default;
	std::unordered_map<std::string, CommandFunc> commands;
};
