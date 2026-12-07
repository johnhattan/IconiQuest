#include "pch.hpp"

#include "Actor.hpp"
#include "Commands.hpp"
#include "Location.hpp"
#include "World.hpp"

namespace
{
	std::string trim(std::string value)
	{
		std::string retVal;
		auto itStart = std::find_if_not(value.begin(), value.end(), [](unsigned char ch) { return std::isspace(ch) != 0; });
		auto itEnd = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
		if (itStart < itEnd)
			retVal = std::string(itStart, itEnd);
		return retVal;
	}

	bool cmdGo(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty())
		{
			const std::string& rDest = rCtx.args[0];
			f32 time = rCtx.actor.props.getFloat("relocaterDestTime", 0.75f);
			std::string easing = rCtx.actor.props.get("relocaterDestEasing", "linear");
			rCtx.world.changeLocation(rDest, time, easing);
			retVal = true;
		}
		return retVal;
	}

	bool cmdLoad(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty())
		{
			rCtx.world.pendingWorldLoad = rCtx.args[0];
			retVal = true;
		}
		return retVal;
	}

	bool cmdReveal(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty() && rCtx.actor.getLocation())
		{
			observer_ptr<Actor> pTarget = rCtx.actor.getLocation()->findActor(rCtx.args[0]);
			if (pTarget)
			{
				pTarget->setHidden(false);
				retVal = true;
			}
		}
		return retVal;
	}

	bool cmdToggle(CommandContext& rCtx)
	{
		bool toggled = rCtx.actor.props.getBool("toggled", false);
		rCtx.actor.props.setBool("toggled", !toggled);
		return true;
	}
} // namespace

CommandRegistry& CommandRegistry::instance()
{
	static CommandRegistry sInstance;
	return sInstance;
}

void CommandRegistry::registerCommand(const std::string& rName, CommandFunc fn)
{
	commands[rName] = std::move(fn);
}

bool CommandRegistry::hasCommand(const std::string& rName) const
{
	return commands.find(rName) != commands.end();
}

bool CommandRegistry::execute(const std::string& rCommandLine, World& rWorld, Actor& rActor, i32 numTaps) const
{
	bool anyExecuted = false;
	std::stringstream ss(rCommandLine);
	std::string segment;
	while (std::getline(ss, segment, ';'))
	{
		segment = trim(segment);
		if (!segment.empty())
		{
			std::stringstream cmdStream(segment);
			std::string cmdName;
			cmdStream >> cmdName;
			if (!cmdName.empty())
			{
				auto it = commands.find(cmdName);
				if (it != commands.end())
				{
					CommandContext ctx{ rWorld, rActor, {}, numTaps };
					std::string arg;
					while (cmdStream >> arg)
						ctx.args.push_back(arg);

					if (it->second(ctx))
						anyExecuted = true;
				}
			}
		}
	}
	return anyExecuted;
}

void CommandRegistry::registerDefaultCommands()
{
	registerCommand("go", cmdGo);
	registerCommand("load", cmdLoad);
	registerCommand("reveal", cmdReveal);
	registerCommand("reveal_sync", cmdReveal);
	registerCommand("toggle", cmdToggle);
}
