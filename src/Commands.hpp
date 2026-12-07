#pragma once
#include "pch.hpp"

struct World;
class Actor;

struct CommandContext
{
	World& world;
	Actor& actor;
	std::vector<std::string> args;
	i32 numTaps = 1;
};

using CommandFunc = std::function<bool(CommandContext&)>;

class CommandRegistry
{
public:
	static CommandRegistry& instance();

	void registerCommand(const std::string& rName, CommandFunc fn);
	bool hasCommand(const std::string& rName) const;
	bool execute(const std::string& rCommandLine, World& rWorld, Actor& rActor, i32 numTaps = 1) const;
	void registerDefaultCommands();

private:
	CommandRegistry() = default;
	std::unordered_map<std::string, CommandFunc> commands;
};
