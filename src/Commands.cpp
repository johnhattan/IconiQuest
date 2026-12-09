#include "pch.hpp"

#include "Animation.hpp"
#include "AudioEngine.hpp"
#include "Commands.hpp"
#include "Glyph.hpp"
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

	bool cmdRelocate(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty())
		{
			const std::string& rDest = rCtx.args[0];
			f32 time = rCtx.getFloat("time", rCtx.actor.props.getFloat("relocaterDestTime", 0.75f));
			std::string easing = rCtx.get("ease", rCtx.actor.props.get("relocaterDestEasing", "linear"));
			std::string sound = rCtx.get("sound", rCtx.actor.props.get("soundRelocate", ""));
			if (!sound.empty())
				AudioEngine::instance().playSfx(sound);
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
			std::string sound = rCtx.get("sound", rCtx.actor.props.get("soundReveal", ""));
			bool reversible = rCtx.get("reversible", "true") != "false";
			std::string ifVisible = rCtx.get("ifVisible", "");
			bool anyRevealed = false;
			for (const std::string& rTargetName : rCtx.args)
			{
				observer_ptr<Glyph> pTarget = rCtx.actor.getLocation()->findActor(rTargetName);
				if (pTarget)
				{
					bool canReveal = ifVisible.empty();
					if (!canReveal)
					{
						canReveal = rCtx.visibleAtStart.find(ifVisible) != rCtx.visibleAtStart.end();
					}

					if (canReveal)
					{
						bool targetHidden = pTarget->isHidden();
						if (!reversible)
						{
							if (targetHidden)
							{
								pTarget->setHidden(false);
								rCtx.actor.props.setBool(rTargetName + "Revealed", true);
								rCtx.actor.onPlace();
								anyRevealed = true;
							}
						}
						else
						{
							pTarget->setHidden(!targetHidden);
							rCtx.actor.props.setBool(rTargetName + "Revealed", targetHidden);
							rCtx.actor.onPlace();
							anyRevealed = true;
						}
					}
				}
			}
			if (anyRevealed && !sound.empty())
				AudioEngine::instance().playSfx(sound);
			retVal = anyRevealed;
		}
		return retVal;
	}

	bool cmdMoveRelative(CommandContext& rCtx)
	{
		bool retVal = false;
		if (rCtx.args.size() >= 2)
		{
			try
			{
				f32 deltaX = std::stof(rCtx.args[0]);
				f32 deltaY = std::stof(rCtx.args[1]);
				bool reversible = rCtx.get("reversible", "true") != "false";
				bool moved = rCtx.actor.props.getBool("moved", false);
				bool shouldMove = reversible || !moved;

				if (shouldMove)
				{
					f32Point target = rCtx.actor.getPos();
					if (reversible && moved)
						target = rCtx.actor.getOrgPos();
					else
					{
						if (reversible)
							target = rCtx.actor.getOrgPos();
						target += f32Point(deltaX, deltaY);
					}

					f32Point start = rCtx.actor.getPos();
					f32Point distance = target - start;
					f32 moveDistance = std::sqrt(distance.x * distance.x + distance.y * distance.y);
					f32 moveSpeed = rCtx.world.props.getFloat("moveSpeed", 200.0f);
					f32 duration = rCtx.getFloat("time", moveDistance / std::max(moveSpeed, 1.0f));
					std::string easing = rCtx.get("ease", "linear");
					std::string sound = rCtx.get("sound", "");

					rCtx.actor.animateTo(target, duration, easing);
					rCtx.actor.props.setBool("moved", reversible ? !moved : true);
					if (!sound.empty())
						AudioEngine::instance().playSfx(sound);
					retVal = true;
				}
			} catch (...)
			{
				retVal = false;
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

	bool cmdPlay(CommandContext& rCtx)
	{
		bool retVal = false;
		for (const std::string& rSoundName : rCtx.args)
		{
			if (!rSoundName.empty())
			{
				AudioEngine::instance().playSfx(rSoundName);
				retVal = true;
			}
		}
		return retVal;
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

bool CommandRegistry::execute(const std::string& rCommandLine, World& rWorld, Glyph& rActor, i32 numTaps) const
{
	bool anyExecuted = false;
	std::unordered_set<std::string> visibleAtStart;
	if (rActor.getLocation())
	{
		for (observer_ptr<Glyph> pActor : rActor.getLocation()->getAllActors())
		{
			if (pActor && !pActor->isHidden())
			{
				visibleAtStart.insert(pActor->getId());
				visibleAtStart.insert(pActor->getName());
			}
		}
	}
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
					CommandContext ctx{ rWorld, rActor, {}, {}, numTaps, visibleAtStart };
					std::string token;
					while (cmdStream >> token)
					{
						usize eqPos = token.find('=');
						if (eqPos != std::string::npos && eqPos > 0)
							ctx.kwargs[token.substr(0, eqPos)] = token.substr(eqPos + 1);
						else
							ctx.args.push_back(token);
					}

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
	registerCommand("relocate", cmdRelocate);
	registerCommand("go", cmdRelocate);
	registerCommand("load", cmdLoad);
	registerCommand("reveal", cmdReveal);
	registerCommand("reveal_sync", cmdReveal);
	registerCommand("toggle", cmdToggle);
	registerCommand("moverelative", cmdMoveRelative);
	registerCommand("play", cmdPlay);
}
