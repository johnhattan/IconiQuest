#include "pch.hpp"

#include "Commands.hpp"
#include "iqh.hpp"

namespace
{
	struct ScriptValue
	{
		std::string text;
		bool isKnown = false;
		bool isNumber = false;
		f32 number = 0.0f;
	};

	bool isQuotedString(const std::string& rValue)
	{
		bool retVal = false;
		if (rValue.size() >= 2)
		{
			char first = rValue.front();
			char last = rValue.back();
			bool singleQuoted = first == '\'' && last == '\'';
			retVal = singleQuoted;
		}
		return retVal;
	}

	bool hasInvalidDoubleQuoteDelimiter(const std::string& rLine)
	{
		bool retVal = false;
		bool inSingleQuote = false;
		bool escaped = false;

		for (usize i = 0; i < rLine.size() && !retVal; ++i)
		{
			char ch = rLine[i];
			if (escaped)
				escaped = false;
			else if (ch == '\\')
				escaped = true;
			else if (ch == '\'')
				inSingleQuote = !inSingleQuote;
			else if (ch == '"' && !inSingleQuote)
				retVal = true;
		}

		return retVal;
	}

	bool isEscaped(const std::string& rText, usize index)
	{
		bool retVal = false;
		if (index > 0 && index <= rText.size())
		{
			usize slashCount = 0;
			usize i = index;
			while (i > 0 && rText[i - 1] == '\\')
			{
				++slashCount;
				--i;
			}
			retVal = (slashCount % 2) == 1;
		}
		return retVal;
	}

	std::string stripQuotes(const std::string& rValue)
	{
		std::string retVal = rValue;
		if (isQuotedString(rValue))
			retVal = rValue.substr(1, rValue.size() - 2);
		return retVal;
	}

	std::string unescapeScriptString(const std::string& rValue)
	{
		std::string retVal;
		retVal.reserve(rValue.size());
		for (usize i = 0; i < rValue.size(); ++i)
		{
			char ch = rValue[i];
			if (ch == '\\' && i + 1 < rValue.size())
			{
				char next = rValue[i + 1];
				if (next == 'n')
				{
					retVal.push_back('\n');
					++i;
				}
				else if (next == 't')
				{
					retVal.push_back('\t');
					++i;
				}
				else if (next == '\\')
				{
					retVal.push_back('\\');
					++i;
				}
				else if (next == '"')
				{
					retVal.push_back('"');
					++i;
				}
				else if (next == '\'')
				{
					retVal.push_back('\'');
					++i;
				}
				else
					retVal.push_back(ch);
			}
			else
				retVal.push_back(ch);
		}
		return retVal;
	}

	std::vector<std::string> splitTokensPreservingQuotes(const std::string& rLine)
	{
		std::vector<std::string> retVal;
		std::string token;
		bool inQuote = false;
		char quoteChar = '\0';

		for (usize i = 0; i < rLine.size(); ++i)
		{
			char ch = rLine[i];
			bool isWhitespace = std::isspace((unsigned char)ch) != 0;
			if (inQuote)
			{
				token.push_back(ch);
				if (ch == quoteChar && !isEscaped(rLine, i))
					inQuote = false;
			}
			else
			{
				if (ch == '\'')
				{
					token.push_back(ch);
					inQuote = true;
					quoteChar = ch;
				}
				else if (isWhitespace)
				{
					if (!token.empty())
					{
						retVal.push_back(std::move(token));
						token.clear();
					}
				}
				else
					token.push_back(ch);
			}
		}

		if (!token.empty())
			retVal.push_back(std::move(token));
		return retVal;
	}

	std::vector<std::string> splitScriptStatements(const std::string& rScript)
	{
		std::vector<std::string> retVal;
		std::string current;
		bool inQuote = false;
		char quoteChar = '\0';

		for (usize i = 0; i < rScript.size(); ++i)
		{
			char ch = rScript[i];
			if (inQuote)
			{
				current.push_back(ch);
				if (ch == quoteChar && !isEscaped(rScript, i))
					inQuote = false;
			}
			else
			{
				bool isSeparator = ch == ';' || ch == '\n' || ch == '\r';
				if (ch == '\'')
				{
					current.push_back(ch);
					inQuote = true;
					quoteChar = ch;
				}
				else if (isSeparator)
				{
					std::string normalized = trim(current);
					if (!normalized.empty())
						retVal.push_back(std::move(normalized));
					current.clear();
				}
				else
					current.push_back(ch);
			}
		}

		std::string tail = trim(current);
		if (!tail.empty())
			retVal.push_back(std::move(tail));
		return retVal;
	}

	bool splitReference(const std::string& rValue, std::string& rObjectName, std::string& rMemberName)
	{
		bool retVal = false;
		usize dotPos = rValue.find('.');
		if (dotPos != std::string::npos && dotPos > 0 && dotPos + 1 < rValue.size())
		{
			rObjectName = rValue.substr(0, dotPos);
			rMemberName = rValue.substr(dotPos + 1);
			retVal = true;
		}
		return retVal;
	}

	bool isNilLiteral(const std::string& rValue)
	{
		std::string trimmed = trim(rValue);
		bool retVal = !trimmed.empty() && !isQuotedString(trimmed) && toLower(trimmed) == "nil";
		return retVal;
	}

	bool startsWithKeyword(const std::string& rLine, const std::string& rKeyword)
	{
		bool retVal = false;
		std::string loweredLine = toLower(trim(rLine));
		std::string loweredKeyword = toLower(rKeyword);
		if (loweredLine == loweredKeyword)
			retVal = true;
		else if (loweredLine.size() > loweredKeyword.size() && loweredLine.compare(0, loweredKeyword.size(), loweredKeyword) == 0)
		{
			char next = loweredLine[loweredKeyword.size()];
			retVal = std::isspace((unsigned char)next) != 0;
		}
		return retVal;
	}

	std::string extractKeywordPayload(const std::string& rLine, const std::string& rKeyword)
	{
		std::string retVal;
		if (startsWithKeyword(rLine, rKeyword))
		{
			std::string loweredLine = toLower(trim(rLine));
			usize keywordLength = rKeyword.size();
			if (loweredLine.size() > keywordLength)
				retVal = trim(rLine.substr(keywordLength));
		}
		return retVal;
	}

	bool isAssignmentStatement(const std::string& rLine)
	{
		bool retVal = false;
		if (!(startsWithKeyword(rLine, "if") || startsWithKeyword(rLine, "while")))
		{
			usize eqPos = rLine.find('=');
			if (eqPos != std::string::npos && eqPos > 0)
			{
				char prev = rLine[eqPos - 1];
				char next = (eqPos + 1 < rLine.size()) ? rLine[eqPos + 1] : '\0';
				bool isComparator = (prev == '!' || prev == '<' || prev == '>' || prev == '=' || next == '=');
				if (!isComparator)
				{
					std::string lhs = trim(rLine.substr(0, eqPos));
					bool lhsHasWhitespace = lhs.find_first_of(" \t\r\n") != std::string::npos;
					retVal = !lhs.empty() && !lhsHasWhitespace;
				}
			}
		}
		return retVal;
	}

	bool parseOptionsBlock(
	    const std::string& rLine,
	    std::string& outCommandPart,
	    std::unordered_map<std::string, std::string>& outOptionKv,
	    std::string& outError)
	{
		bool retVal = true;
		outCommandPart = trim(rLine);
		outOptionKv.clear();
		outError.clear();

		usize openBrace = std::string::npos;
		bool inQuote = false;
		char quoteChar = '\0';
		for (usize i = 0; i < outCommandPart.size() && openBrace == std::string::npos; ++i)
		{
			char ch = outCommandPart[i];
			if (inQuote)
			{
				if (ch == quoteChar && !isEscaped(outCommandPart, i))
					inQuote = false;
			}
			else
			{
				if (ch == '\'')
				{
					inQuote = true;
					quoteChar = ch;
				}
				else if (ch == '{')
					openBrace = i;
			}
		}

		if (openBrace != std::string::npos)
		{
			usize closeBrace = std::string::npos;
			inQuote = false;
			quoteChar = '\0';
			for (usize i = openBrace + 1; i < outCommandPart.size() && closeBrace == std::string::npos; ++i)
			{
				char ch = outCommandPart[i];
				if (inQuote)
				{
					if (ch == quoteChar && !isEscaped(outCommandPart, i))
						inQuote = false;
				}
				else
				{
					if (ch == '\'')
					{
						inQuote = true;
						quoteChar = ch;
					}
					else if (ch == '}')
						closeBrace = i;
					else if (ch == '{')
					{
						outError = "Nested '{' is not supported in options block.";
						retVal = false;
					}
				}
			}

			if (closeBrace == std::string::npos)
			{
				outError = "Missing closing '}' for options block.";
				retVal = false;
			}

			if (retVal)
			{
				std::string tail = trim(outCommandPart.substr(closeBrace + 1));
				if (!tail.empty())
				{
					outError = "Unexpected text after options block: " + tail;
					retVal = false;
				}
			}

			if (retVal)
			{
				std::string body = trim(outCommandPart.substr(openBrace + 1, closeBrace - openBrace - 1));
				outCommandPart = trim(outCommandPart.substr(0, openBrace));
				if (outCommandPart.empty())
				{
					outError = "Options block requires a command before '{'.";
					retVal = false;
				}
				else if (!body.empty())
				{
					std::vector<std::string> optionTokens = splitTokensPreservingQuotes(body);
					for (usize i = 0; i < optionTokens.size() && retVal; ++i)
					{
						const std::string& rToken = optionTokens[i];
						usize eqPos = rToken.find('=');
						if (eqPos == std::string::npos || eqPos == 0 || eqPos + 1 >= rToken.size())
						{
							outError = "Invalid option token in block: " + rToken;
							retVal = false;
						}
						else
						{
							outOptionKv[rToken.substr(0, eqPos)] = rToken.substr(eqPos + 1);
						}
					}
				}
			}
		}

		return retVal;
	}

	struct MiniInterpreter
	{
		struct IfBounds
		{
			std::vector<usize> elseIfIndices;
			usize elseIndex = std::string::npos;
			usize endIfIndex = std::string::npos;
			bool isValid = false;
		};

		World& world;
		observer_ptr<Glyph> pRootGlyph;
		observer_ptr<GlyphContainer> pRootLocation;
		observer_ptr<Glyph> pDroppedGlyph;
		i32 numTaps;
		const std::function<bool(observer_ptr<Glyph>, observer_ptr<GlyphContainer>, const std::string&, std::vector<std::string>, std::unordered_map<std::string, std::string>)>& commandInvoker;
		std::unordered_map<std::string, std::string> locals;
		bool hasParseError = false;

		void reportParseError(const std::string& rMessage, const std::string& rLine) const
		{
			std::cerr << "[Commands] Script parse error: " << rMessage;
			if (!rLine.empty())
				std::cerr << " (line: " << rLine << ")";
			std::cerr << std::endl;
		}

		observer_ptr<Glyph> findGlyph(const std::string& rName) const
		{
			observer_ptr<Glyph> retVal = nullptr;
			observer_ptr<GlyphContainer> pLocation = pRootGlyph ? pRootGlyph->getLocation() : pRootLocation;
			if (!pLocation)
				pLocation = world.getCurrentLocation();
			if (pLocation && !rName.empty())
				retVal = pLocation->findGlyph(rName);
			if (!retVal && !rName.empty())
			{
				for (uindex podIdx = 0; podIdx < world.pods.size() && !retVal; ++podIdx)
				{
					const Pod& rPod = *world.pods[podIdx];
					for (uindex slotIdx = 0; slotIdx < rPod.glyphs.size() && !retVal; ++slotIdx)
					{
						const auto& pSlot = rPod.glyphs[slotIdx];
						if (pSlot && (pSlot->getId() == rName || pSlot->getName() == rName))
							retVal = pSlot.get();
					}
				}
			}
			return retVal;
		}

		ScriptValue makeKnownValue(const std::string& rText) const
		{
			ScriptValue retVal;
			retVal.text = rText;
			retVal.isKnown = true;
			retVal.isNumber = tryParseFloat(rText, retVal.number);
			return retVal;
		}

		bool tryGetGlyphPropertyForScript(const Glyph& rGlyph, const std::string& rPropertyName, std::string& outValue, bool& outExists) const
		{
			bool retVal = true;
			outExists = rGlyph.props.has(rPropertyName);
			outValue = rGlyph.props.get(rPropertyName);
			if (rPropertyName == "visible" && !outExists)
			{
				outValue = rGlyph.isHidden() ? "false" : "true";
				outExists = true;
			}
			return retVal;
		}

		struct PropertyTarget
		{
			observer_ptr<PropertyDictionary> pProps;
			observer_ptr<Glyph> pGlyph;
			bool isNullDropped = false;
		};

		PropertyTarget resolvePropertyTarget(const std::string& rObjectName) const
		{
			PropertyTarget retVal;
			std::string objectLower = toLower(rObjectName);
			if (objectLower == "world")
				retVal.pProps = &world.getProps();
			else if (pRootGlyph && (objectLower == "this" || rObjectName == pRootGlyph->getName() || rObjectName == pRootGlyph->getId()))
			{
				retVal.pProps = &pRootGlyph->props;
				retVal.pGlyph = pRootGlyph;
			}
			else if (!pRootGlyph && pRootLocation && (objectLower == "this" || rObjectName == pRootLocation->getName() || rObjectName == pRootLocation->getId()))
				retVal.pProps = &pRootLocation->props;
			else if (objectLower == "dropped")
			{
				if (pDroppedGlyph)
				{
					retVal.pProps = &pDroppedGlyph->props;
					retVal.pGlyph = pDroppedGlyph;
				}
				else
					retVal.isNullDropped = true;
			}
			else
			{
				observer_ptr<Glyph> pGlyph = findGlyph(rObjectName);
				if (pGlyph)
				{
					retVal.pProps = &pGlyph->props;
					retVal.pGlyph = pGlyph;
				}
			}
			return retVal;
		}

		bool tryResolveProperty(const std::string& rReference, std::string& outValue, bool& outExists) const
		{
			bool retVal = false;
			outExists = false;
			std::string objectName;
			std::string propertyName;
			if (splitReference(rReference, objectName, propertyName))
			{
				PropertyTarget target = resolvePropertyTarget(objectName);
				if (target.pGlyph)
					retVal = tryGetGlyphPropertyForScript(*target.pGlyph, propertyName, outValue, outExists);
				else if (target.pProps)
				{
					outExists = target.pProps->has(propertyName);
					outValue = target.pProps->get(propertyName);
					retVal = true;
				}
				else if (target.isNullDropped)
					retVal = true;
			}
			return retVal;
		}

		bool assignProperty(const std::string& rReference, const std::string& rValue)
		{
			bool retVal = false;
			std::string objectName;
			std::string propertyName;
			if (splitReference(rReference, objectName, propertyName))
			{
				PropertyTarget target = resolvePropertyTarget(objectName);
				if (target.pProps)
				{
					target.pProps->set(propertyName, rValue);
					retVal = true;
				}
			}
			return retVal;
		}

		bool removeProperty(const std::string& rReference)
		{
			bool retVal = false;
			std::string objectName;
			std::string propertyName;
			if (splitReference(rReference, objectName, propertyName))
			{
				PropertyTarget target = resolvePropertyTarget(objectName);
				if (target.pProps)
				{
					target.pProps->remove(propertyName);
					retVal = true;
				}
			}
			return retVal;
		}

		ScriptValue resolveToken(const std::string& rToken) const
		{
			ScriptValue retVal;
			if (isQuotedString(rToken))
				retVal = makeKnownValue(stripQuotes(rToken));
			else
			{
				auto itLocal = locals.find(rToken);
				if (itLocal != locals.end())
					retVal = makeKnownValue(itLocal->second);
				else
				{
					std::string propValue;
					bool propExists = false;
					if (tryResolveProperty(rToken, propValue, propExists))
					{
						if (propExists)
							retVal = makeKnownValue(propValue);
						else
							retVal = makeKnownValue("");
					}
					else
					{
						f32 parsedNumber = 0.0f;
						if (tryParseFloat(rToken, parsedNumber))
							retVal = makeKnownValue(fmt::to_string(parsedNumber));
						else
						{
							std::string lowered = toLower(rToken);
							if (lowered == "true" || lowered == "false")
								retVal = makeKnownValue(lowered);
						}
					}
				}
			}
			return retVal;
		}

		ScriptValue evaluateExpression(const std::string& rExpression) const
		{
			ScriptValue retVal;
			std::string trimmed = trim(rExpression);
			std::string loweredExpr = toLower(trimmed);
			if (loweredExpr.rfind("rand(", 0) == 0 && trimmed.back() == ')')
			{
				std::string inner = trimmed.substr(5, trimmed.size() - 6);
				usize commaPos = inner.find(',');
				i32 minVal = 0;
				i32 maxVal = 1;
				if (commaPos != std::string::npos)
				{
					ScriptValue minSv = evaluateExpression(inner.substr(0, commaPos));
					ScriptValue maxSv = evaluateExpression(inner.substr(commaPos + 1));
					if (minSv.isNumber)
						minVal = static_cast<i32>(minSv.number);
					if (maxSv.isNumber)
						maxVal = static_cast<i32>(maxSv.number);
				}
				else if (!trim(inner).empty())
				{
					ScriptValue maxSv = evaluateExpression(inner);
					if (maxSv.isNumber)
						maxVal = static_cast<i32>(maxSv.number);
				}
				if (minVal > maxVal)
					std::swap(minVal, maxVal);
				static bool seeded = false;
				if (!seeded)
				{
					std::srand(static_cast<unsigned int>(std::time(nullptr)));
					seeded = true;
				}
				i32 result = minVal + (std::rand() % (maxVal - minVal + 1));
				retVal = makeKnownValue(std::to_string(result));
			}
			else
			{
				std::vector<std::string> tokens = splitTokensPreservingQuotes(rExpression);
				if (tokens.size() == 1)
				{
					ScriptValue single = resolveToken(tokens[0]);
					if (single.isKnown)
						retVal = single;
					else
						retVal = makeKnownValue(tokens[0]);
				}
				else if (tokens.size() >= 3)
				{
					ScriptValue first = resolveToken(tokens[0]);
					if (first.isKnown && first.isNumber)
					{
						bool isValidMath = true;
						f32 current = first.number;
						for (usize i = 1; i + 1 < tokens.size() && isValidMath; i += 2)
						{
							std::string op = tokens[i];
							ScriptValue rhs = resolveToken(tokens[i + 1]);
							if (!rhs.isKnown || !rhs.isNumber || (op != "+" && op != "-"))
							{
								isValidMath = false;
							}
							else if (op == "+")
								current += rhs.number;
							else
								current -= rhs.number;
						}
						if (isValidMath && (tokens.size() % 2 == 1))
							retVal = makeKnownValue(fmt::to_string(current));
					}

					if (!retVal.isKnown)
						retVal = makeKnownValue(rExpression);
				}
				else
					retVal = makeKnownValue(rExpression);
			}
			return retVal;
		}

		bool evaluateCondition(const std::string& rCondition) const
		{
			bool retVal = false;
			std::string trimmedCond = trim(rCondition);
			std::string loweredCond = toLower(trimmedCond);

			// Check logical 'or' / 'and' outside single quotes (lowest precedence first)
			auto findLogicalOp = [&](const std::string& rOp) -> usize {
				usize found = std::string::npos;
				bool inQ = false;
				for (usize i = 0; i + rOp.size() <= loweredCond.size() && found == std::string::npos; ++i)
				{
					char ch = trimmedCond[i];
					if (inQ)
					{
						if (ch == '\'' && !isEscaped(trimmedCond, i))
							inQ = false;
					}
					else if (ch == '\'')
					{
						inQ = true;
					}
					else if (loweredCond.compare(i, rOp.size(), rOp) == 0)
					{
						found = i;
					}
				}
				return found;
			};

			usize orPos = findLogicalOp(" or ");
			usize andPos = (orPos == std::string::npos) ? findLogicalOp(" and ") : std::string::npos;
			if (orPos != std::string::npos)
			{
				retVal = evaluateCondition(trimmedCond.substr(0, orPos)) || evaluateCondition(trimmedCond.substr(orPos + 4));
			}
			else if (andPos != std::string::npos)
			{
				retVal = evaluateCondition(trimmedCond.substr(0, andPos)) && evaluateCondition(trimmedCond.substr(andPos + 5));
			}
			else if (loweredCond.rfind("not ", 0) == 0)
			{
				retVal = !evaluateCondition(trimmedCond.substr(4));
			}
			else
			{
				static constexpr std::array<std::string_view, 6> kOperators = { "==", "!=", "<=", ">=", "<", ">" };
				std::string_view opUsed;
				usize opPos = std::string::npos;
				bool inQuote = false;
				char quoteChar = '\0';

				for (usize i = 0; i < rCondition.size() && opPos == std::string::npos; ++i)
				{
					char ch = rCondition[i];
					if (inQuote)
					{
						if (ch == quoteChar && !isEscaped(rCondition, i))
							inQuote = false;
					}
					else
					{
						if (ch == '\'')
						{
							inQuote = true;
							quoteChar = ch;
						}
						else
						{
							for (usize opIdx = 0; opIdx < kOperators.size() && opPos == std::string::npos; ++opIdx)
							{
								std::string_view op = kOperators[opIdx];
								if (i + op.size() <= rCondition.size() && rCondition.compare(i, op.size(), op) == 0)
								{
									opUsed = op;
									opPos = i;
								}
							}
						}
					}
				}

				if (opPos == std::string::npos)
				{
					bool handledHas = false;
					std::stringstream condStream(rCondition);
					std::string first;
					std::string second;
					condStream >> first >> second;
					if (!first.empty() && !second.empty())
					{
						std::string firstLower = toLower(first);
						observer_ptr<Glyph> pSubj = nullptr;
						if (firstLower == "has")
						{
							pSubj = pRootGlyph;
							handledHas = true;
						}
						else if (firstLower.size() > 4 && firstLower.compare(firstLower.size() - 4, 4, ".has") == 0)
						{
							std::string subjName = first.substr(0, first.size() - 4);
							pSubj = findGlyph(subjName);
							handledHas = true;
						}
						if (handledHas && pSubj)
						{
							if (equalsIgnoreCase(second, "anything") || equalsIgnoreCase(second, "any"))
								retVal = !pSubj->getChildren().empty();
							else
								retVal = (pSubj->findChild(second) != nullptr);
						}
					}

					if (!handledHas)
					{
						ScriptValue value = evaluateExpression(rCondition);
						std::string lowered = toLower(value.text);
						if (value.isNumber)
							retVal = std::abs(value.number) > 0.0001f;
						else if (lowered == "true")
							retVal = true;
						else if (lowered == "false")
							retVal = false;
						else
							retVal = !value.text.empty();
					}
				}
				else
				{
					std::string lhsText = trim(rCondition.substr(0, opPos));
					std::string rhsText = trim(rCondition.substr(opPos + opUsed.size()));
					bool lhsNil = isNilLiteral(lhsText);
					bool rhsNil = isNilLiteral(rhsText);
					if ((opUsed == "==" || opUsed == "!=") && (lhsNil || rhsNil))
					{
						if (lhsNil && rhsNil)
							retVal = opUsed == "==";
						else
						{
							std::string refText = lhsNil ? rhsText : lhsText;
							std::string dummyValue;
							bool propExists = false;
							bool resolved = tryResolveProperty(refText, dummyValue, propExists);
							bool isNil = !resolved || !propExists;
							retVal = opUsed == "==" ? isNil : !isNil;
						}
					}
					else
					{
						ScriptValue lhs = evaluateExpression(lhsText);
						ScriptValue rhs = evaluateExpression(rhsText);
						bool numericCompare = lhs.isNumber && rhs.isNumber;

						if (opUsed == "==")
						{
							if (numericCompare)
								retVal = std::abs(lhs.number - rhs.number) <= 0.0001f;
							else
								retVal = lhs.text == rhs.text;
						}
						else if (opUsed == "!=")
						{
							if (numericCompare)
								retVal = std::abs(lhs.number - rhs.number) > 0.0001f;
							else
								retVal = lhs.text != rhs.text;
						}
						else if (numericCompare)
						{
							if (opUsed == "<")
								retVal = lhs.number < rhs.number;
							else if (opUsed == "<=")
								retVal = lhs.number <= rhs.number;
							else if (opUsed == ">")
								retVal = lhs.number > rhs.number;
							else if (opUsed == ">=")
								retVal = lhs.number >= rhs.number;
						}
					}
				}
			}
			return retVal;
		}

		IfBounds findIfBounds(const std::vector<std::string>& rStatements, usize ifIndex, usize endExclusive)
		{
			IfBounds retVal;
			i32 depth = 0;
			for (usize i = ifIndex + 1; i < endExclusive && !retVal.isValid; ++i)
			{
				const std::string& rLine = rStatements[i];
				if (startsWithKeyword(rLine, "if"))
					++depth;
				else if (startsWithKeyword(rLine, "endif"))
				{
					if (depth == 0)
					{
						retVal.endIfIndex = i;
						retVal.isValid = true;
					}
					else
						--depth;
				}
				else if (depth == 0 && startsWithKeyword(rLine, "elseif"))
				{
					if (retVal.elseIndex == std::string::npos)
						retVal.elseIfIndices.push_back(i);
				}
				else if (depth == 0 && startsWithKeyword(rLine, "else"))
				{
					if (retVal.elseIndex == std::string::npos)
					{
						retVal.elseIndex = i;
						std::string elsePayload = extractKeywordPayload(rLine, "else");
						if (!elsePayload.empty())
						{
							reportParseError("ELSE cannot have a condition. Use ELSEIF.", rLine);
							hasParseError = true;
						}
					}
				}
			}
			return retVal;
		}

		bool findWhileEnd(const std::vector<std::string>& rStatements, usize whileIndex, usize endExclusive, usize& outEndWhileIndex) const
		{
			bool retVal = false;
			outEndWhileIndex = std::string::npos;
			i32 depth = 0;
			for (usize i = whileIndex + 1; i < endExclusive && !retVal; ++i)
			{
				const std::string& rLine = rStatements[i];
				if (startsWithKeyword(rLine, "while"))
					++depth;
				else if (startsWithKeyword(rLine, "endwhile"))
				{
					if (depth == 0)
					{
						outEndWhileIndex = i;
						retVal = true;
					}
					else
						--depth;
				}
			}
			return retVal;
		}

		bool executeCommandStatement(const std::string& rLine)
		{
			bool retVal = false;
			std::string commandPart;
			std::unordered_map<std::string, std::string> optionKv;
			std::string optionError;
			bool optionsOk = parseOptionsBlock(rLine, commandPart, optionKv, optionError);
			std::vector<std::string> tokens;
			if (optionsOk)
				tokens = splitTokensPreservingQuotes(commandPart);
			else
				std::cerr << "[Commands] Script parse error: " << optionError << " (line: " << rLine << ")" << std::endl;

			if (!tokens.empty())
			{
				observer_ptr<Glyph> pTarget = pRootGlyph;
				std::string commandName = tokens[0];
				bool targetMissing = false;
				std::string objectName;
				std::string memberName;
				if (splitReference(tokens[0], objectName, memberName))
				{
					std::string objectLower = toLower(objectName);
					if (objectLower == "this")
					{
						commandName = memberName;
					}
					else if (objectLower == "dropped")
					{
						pTarget = pDroppedGlyph;
						commandName = memberName;
						targetMissing = (pDroppedGlyph == nullptr);
					}
					else
					{
						observer_ptr<Glyph> pCandidate = findGlyph(objectName);
						if (pCandidate)
						{
							pTarget = pCandidate;
							commandName = memberName;
						}
					}
				}

				std::vector<std::string> args;
				std::unordered_map<std::string, std::string> kwargs;
				bool hasInlineOptions = false;
				for (usize i = 1; i < tokens.size(); ++i)
				{
					std::string token = tokens[i];
					if (token.find('=') != std::string::npos && !isQuotedString(token))
					{
						std::cerr << "[Commands] Script parse error: Inline key=value command options are no longer supported; use { key=value }."
						          << " (line: " << rLine << ")" << std::endl;
						hasInlineOptions = true;
					}
					else if (!hasInlineOptions)
					{
						ScriptValue resolved = evaluateExpression(token);
						args.push_back(resolved.isKnown ? resolved.text : stripQuotes(token));
					}
				}
				if (!hasInlineOptions && !targetMissing)
				{
					for (const auto& [rKey, rValueToken] : optionKv)
					{
						ScriptValue resolved = evaluateExpression(rValueToken);
						kwargs[rKey] = resolved.isKnown ? resolved.text : stripQuotes(rValueToken);
					}

					retVal = commandInvoker(pTarget, pTarget ? pTarget->getLocation() : pRootLocation, commandName, std::move(args), std::move(kwargs));
				}
			}
			return retVal;
		}

		bool executeStatement(const std::string& rLine)
		{
			bool retVal = false;
			if (hasInvalidDoubleQuoteDelimiter(rLine))
			{
				reportParseError("Double-quote string delimiters are not supported. Use single quotes.", rLine);
				hasParseError = true;
			}
			else if (isAssignmentStatement(rLine))
			{
				usize eqPos = rLine.find('=');
				std::string lhs = trim(rLine.substr(0, eqPos));
				std::string rhs = trim(rLine.substr(eqPos + 1));
				bool rhsIsNil = isNilLiteral(rhs);
				if (lhs.find('.') != std::string::npos)
				{
					if (rhsIsNil)
						retVal = removeProperty(lhs);
					else
					{
						ScriptValue evaluated = evaluateExpression(rhs);
						std::string value = evaluated.isKnown ? evaluated.text : rhs;
						retVal = assignProperty(lhs, value);
					}
				}
				else
				{
					if (rhsIsNil)
						locals.erase(lhs);
					else
					{
						ScriptValue evaluated = evaluateExpression(rhs);
						std::string value = evaluated.isKnown ? evaluated.text : rhs;
						locals[lhs] = value;
					}
					retVal = true;
				}
			}
			else
				retVal = executeCommandStatement(rLine);
			return retVal;
		}

		bool executeRange(const std::vector<std::string>& rStatements, usize startIndex, usize endExclusive)
		{
			bool retVal = false;
			usize i = startIndex;
			while (i < endExclusive)
			{
				const std::string& rLine = rStatements[i];
				if (startsWithKeyword(rLine, "if"))
				{
					IfBounds ifBounds = findIfBounds(rStatements, i, endExclusive);
					if (ifBounds.isValid)
					{
						std::string condition = extractKeywordPayload(rLine, "if");
						if (condition.empty())
						{
							reportParseError("Missing IF condition.", rLine);
							hasParseError = true;
							i = ifBounds.endIfIndex + 1;
						}
						else if (hasInvalidDoubleQuoteDelimiter(condition))
						{
							reportParseError("Double-quote string delimiters are not supported. Use single quotes.", rLine);
							hasParseError = true;
							i = ifBounds.endIfIndex + 1;
						}
						else
						{
							std::vector<usize> branchHeaders;
							branchHeaders.push_back(i);
							for (usize idx : ifBounds.elseIfIndices)
								branchHeaders.push_back(idx);
							if (ifBounds.elseIndex != std::string::npos)
								branchHeaders.push_back(ifBounds.elseIndex);
							branchHeaders.push_back(ifBounds.endIfIndex);

							bool branchExecuted = false;
							for (usize b = 0; b + 1 < branchHeaders.size() && !branchExecuted; ++b)
							{
								usize headerIndex = branchHeaders[b];
								usize branchEnd = branchHeaders[b + 1];
								const std::string& rHeaderLine = rStatements[headerIndex];
								bool shouldRun = false;

								if (startsWithKeyword(rHeaderLine, "else"))
									shouldRun = true;
								else if (startsWithKeyword(rHeaderLine, "if"))
									shouldRun = evaluateCondition(extractKeywordPayload(rHeaderLine, "if"));
								else if (startsWithKeyword(rHeaderLine, "elseif"))
								{
									std::string elseIfCondition = extractKeywordPayload(rHeaderLine, "elseif");
									if (elseIfCondition.empty())
									{
										reportParseError("Missing ELSEIF condition.", rHeaderLine);
										hasParseError = true;
									}
									else if (hasInvalidDoubleQuoteDelimiter(elseIfCondition))
									{
										reportParseError("Double-quote string delimiters are not supported. Use single quotes.", rHeaderLine);
										hasParseError = true;
									}
									else
										shouldRun = evaluateCondition(elseIfCondition);
								}

								if (shouldRun)
								{
									if (executeRange(rStatements, headerIndex + 1, branchEnd))
										retVal = true;
									branchExecuted = true;
								}
							}
							i = ifBounds.endIfIndex + 1;
						}
					}
					else
					{
						reportParseError("Missing ENDIF for IF block.", rLine);
						hasParseError = true;
						++i;
					}
				}
				else if (startsWithKeyword(rLine, "while"))
				{
					usize endWhileIndex = std::string::npos;
					bool hasEndWhile = findWhileEnd(rStatements, i, endExclusive, endWhileIndex);
					if (hasEndWhile)
					{
						constexpr i32 kLoopLimit = 1024;
						std::string condition = extractKeywordPayload(rLine, "while");
						if (condition.empty())
						{
							reportParseError("Missing WHILE condition.", rLine);
							hasParseError = true;
							i = endWhileIndex + 1;
						}
						else if (hasInvalidDoubleQuoteDelimiter(condition))
						{
							reportParseError("Double-quote string delimiters are not supported. Use single quotes.", rLine);
							hasParseError = true;
							i = endWhileIndex + 1;
						}
						else
						{
							i32 iterations = 0;
							while (evaluateCondition(condition) && iterations < kLoopLimit)
							{
								if (executeRange(rStatements, i + 1, endWhileIndex))
									retVal = true;
								++iterations;
							}
							if (iterations >= kLoopLimit)
								std::cerr << "[Commands] Warning: while loop iteration limit reached for line: " << rLine << std::endl;
							i = endWhileIndex + 1;
						}
					}
					else
					{
						reportParseError("Missing ENDWHILE for WHILE block.", rLine);
						hasParseError = true;
						++i;
					}
				}
				else if (startsWithKeyword(rLine, "elseif") || startsWithKeyword(rLine, "else") || startsWithKeyword(rLine, "endif") || startsWithKeyword(rLine, "endwhile"))
				{
					reportParseError("Unexpected block keyword.", rLine);
					hasParseError = true;
					++i;
				}
				else if (startsWithKeyword(rLine, "rem"))
				{
					++i;
				}
				else
				{
					if (executeStatement(rLine))
						retVal = true;
					++i;
				}
			}
			return retVal;
		}

		bool execute(const std::string& rScript)
		{
			bool retVal = false;
			std::vector<std::string> statements = splitScriptStatements(rScript);
			if (!statements.empty())
				retVal = executeRange(statements, 0, statements.size());
			if (hasParseError)
				retVal = false;
			return retVal;
		}
	};

	bool cmdGo(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty())
		{
			const std::string& rDest = rCtx.args[0];
			f32 defaultTime = rCtx.pGlyph ? rCtx.pGlyph->props.getFloat("relocaterDestTime", 0.75f) : 0.75f;
			std::string defaultEasing = rCtx.pGlyph ? rCtx.pGlyph->props.get("relocaterDestEasing", "linear") : "linear";
			std::string defaultSound = rCtx.pGlyph ? rCtx.pGlyph->props.get("soundRelocate", "") : "";
			f32 time = rCtx.getFloat("time", defaultTime);
			std::string easing = rCtx.get("ease", defaultEasing);
			std::string sound = rCtx.get("sound", defaultSound);
			if (!sound.empty())
				Audio::instance().playSfx(sound);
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

	bool cmdMoveRelative(CommandContext& rCtx)
	{
		bool retVal = false;
		f32 deltaX = 0.0f;
		f32 deltaY = 0.0f;
		if (rCtx.pGlyph && rCtx.args.size() >= 2 && tryParseFloat(rCtx.args[0], deltaX) && tryParseFloat(rCtx.args[1], deltaY))
		{
			bool reversible = rCtx.get("reversible", "false") == "true";
			bool moved = rCtx.pGlyph->props.getBool("moved", false);
			f32Point start = rCtx.pGlyph->getPos();
			f32Point target = start;
			if (reversible)
				target = moved ? rCtx.pGlyph->getOrgPos() : (rCtx.pGlyph->getOrgPos() + f32Point(deltaX, deltaY));
			else
				target = start + f32Point(deltaX, deltaY);

			f32 moveDistance = start.distanceTo(target);
			f32 moveSpeed = rCtx.world.props.getFloat("moveSpeed", 200.0f);
			f32 duration = rCtx.getFloat("time", moveDistance / std::max(moveSpeed, 1.0f));
			std::string easing = rCtx.get("ease", "linear");
			std::string sound = rCtx.get("sound", "");

			rCtx.pGlyph->animateTo(target, duration, easing);
			rCtx.pGlyph->props.setBool("moved", reversible ? !moved : true);
			if (!sound.empty())
				Audio::instance().playSfx(sound);
			retVal = true;
		}
		return retVal;
	}

	bool cmdMove(CommandContext& rCtx)
	{
		bool retVal = false;
		f32 x = 0.0f;
		f32 y = 0.0f;
		if (rCtx.pGlyph && rCtx.args.size() >= 2 && tryParseFloat(rCtx.args[0], x) && tryParseFloat(rCtx.args[1], y))
		{
			f32Point target(x, y);
			f32Point start = rCtx.pGlyph->getPos();
			f32 moveDistance = start.distanceTo(target);
			f32 moveSpeed = rCtx.world.props.getFloat("moveSpeed", 200.0f);
			f32 duration = rCtx.getFloat("time", moveDistance / std::max(moveSpeed, 1.0f));
			std::string easing = rCtx.get("ease", "linear");
			std::string sound = rCtx.get("sound", "");

			rCtx.pGlyph->animateTo(target, duration, easing);
			if (!sound.empty())
				Audio::instance().playSfx(sound);
			retVal = true;
		}
		return retVal;
	}

	bool cmdResize(CommandContext& rCtx)
	{
		bool retVal = false;
		f32 w = 0.0f;
		f32 h = 0.0f;
		if (rCtx.pGlyph && rCtx.args.size() >= 2 && tryParseFloat(rCtx.args[0], w) && tryParseFloat(rCtx.args[1], h))
		{
			rCtx.pGlyph->setSize(w, h);
			retVal = true;
		}
		return retVal;
	}

	bool cmdTake(CommandContext& rCtx)
	{
		bool retVal = false;
		observer_ptr<Glyph> pAccepted = nullptr;
		bool hasTarget = !rCtx.args.empty();
		if (hasTarget)
		{
			std::string target = toLower(rCtx.args[0]);
			if (target == "dropped")
				pAccepted = rCtx.pDroppedGlyph;
			else if (rCtx.pGlyph && rCtx.pGlyph->getLocation())
				pAccepted = rCtx.pGlyph->getLocation()->findGlyph(rCtx.args[0]);
		}
		else
			std::cerr << "[Commands] Script parse error: take requires a target glyph argument." << std::endl;

		if (rCtx.pGlyph && pAccepted && pAccepted != rCtx.pGlyph)
		{
			observer_ptr<GlyphContainer> pTargetLoc = rCtx.pGlyph->getLocation();
			if (pTargetLoc && !rCtx.pGlyph->isDescendantOf(pAccepted))
			{
				bool reposition = rCtx.get("reposition", "true") == "true";
				bool resize = rCtx.get("resize", "false") == "true";
				f32Point targetWorldPos = rCtx.pGlyph->getWorldPos();
				f32 targetWidth = rCtx.pGlyph->getWidth();
				f32 targetHeight = rCtx.pGlyph->getHeight();

				pTargetLoc->takeGlyph(pAccepted);
				retVal = pTargetLoc->reparentGlyph(pAccepted, rCtx.pGlyph);
				if (retVal)
				{
					pAccepted->props.set("container", rCtx.pGlyph->getName());
					pAccepted->props.set("location", pTargetLoc->getName());
					if (reposition)
						pAccepted->setWorldPos(targetWorldPos);
					if (resize)
						pAccepted->setSize(targetWidth, targetHeight);
				}
			}
		}
		return retVal;
	}

	bool cmdToggle(CommandContext& rCtx)
	{
		bool retVal = false;
		if (rCtx.pGlyph)
		{
			std::string propName = rCtx.args.empty() ? "toggled" : rCtx.args[0];
			bool defaultVal = equalsIgnoreCase(propName, "visible");
			rCtx.pGlyph->props.flipBool(propName, defaultVal);
			retVal = true;
		}
		return retVal;
	}

	bool cmdGive(CommandContext& rCtx)
	{
		bool retVal = false;
		if (rCtx.pGlyph && !rCtx.args.empty() && rCtx.pGlyph->getLocation())
		{
			observer_ptr<Glyph> pRecipient = rCtx.pGlyph->getLocation()->findGlyph(rCtx.args[0]);
			if (pRecipient && pRecipient != rCtx.pGlyph && !pRecipient->isDescendantOf(rCtx.pGlyph))
			{
				observer_ptr<GlyphContainer> pTargetLoc = pRecipient->getLocation();
				if (pTargetLoc)
				{
					f32Point targetWorldPos = pRecipient->getWorldPos();
					pTargetLoc->takeGlyph(rCtx.pGlyph);
					retVal = pTargetLoc->reparentGlyph(rCtx.pGlyph, pRecipient);
					if (retVal)
					{
						rCtx.pGlyph->props.set("container", pRecipient->getName());
						rCtx.pGlyph->props.set("location", pTargetLoc->getName());
						if (rCtx.get("reposition", "true") == "true")
							rCtx.pGlyph->setWorldPos(targetWorldPos);
					}
				}
			}
		}
		else if (rCtx.args.empty())
		{
			std::cerr << "[Commands] Script parse error: give requires a recipient glyph argument." << std::endl;
		}
		return retVal;
	}

	bool cmdOnTap(CommandContext& rCtx)
	{
		bool retVal = false;
		if (rCtx.pGlyph)
			retVal = rCtx.pGlyph->onTap(rCtx.numTaps);
		return retVal;
	}

	bool cmdOnDrop(CommandContext& rCtx)
	{
		bool retVal = false;
		if (rCtx.pGlyph)
		{
			observer_ptr<Glyph> pDropItem = rCtx.pDroppedGlyph;
			if (!rCtx.args.empty())
			{
				std::string argLower = toLower(rCtx.args[0]);
				if (argLower == "dropped")
					pDropItem = rCtx.pDroppedGlyph;
				else if (rCtx.pGlyph->getLocation())
					pDropItem = rCtx.pGlyph->getLocation()->findGlyph(rCtx.args[0]);
			}
			if (pDropItem)
				retVal = rCtx.pGlyph->onDrop(pDropItem);
		}
		return retVal;
	}

	bool cmdPlay(CommandContext& rCtx)
	{
		bool retVal = false;
		for (const std::string& rSoundName : rCtx.args)
		{
			if (!rSoundName.empty())
			{
				Audio::instance().playSfx(rSoundName);
				retVal = true;
			}
		}
		return retVal;
	}

	bool cmdPlayTheme(CommandContext& rCtx)
	{
		bool retVal = false;
		if (!rCtx.args.empty())
		{
			std::string themeName = rCtx.args[0];
			i32 loopCount = -1;
			if (rCtx.args.size() >= 2)
				tryParseInt(rCtx.args[1], loopCount);
			Audio::instance().playTheme(themeName, loopCount);
			retVal = true;
		}
		return retVal;
	}

	bool cmdShowNote(CommandContext& rCtx)
	{
		bool retVal = false;
		std::vector<std::string> notes;
		std::string rawContent;
		for (usize i = 0; i < rCtx.args.size(); ++i)
		{
			if (!rawContent.empty())
				rawContent += " ";
			rawContent += rCtx.args[i];
		}

		rawContent = trim(rawContent);
		std::string unescaped = unescapeScriptString(stripQuotes(rawContent));
		std::string trimmed = trim(unescaped);
		if (!trimmed.empty())
		{
			std::vector<std::string> words = splitTokensPreservingQuotes(trimmed);
			std::string textAccumulator;
			for (usize i = 0; i < words.size(); ++i)
			{
				std::string word = stripQuotes(words[i]);
				word = unescapeScriptString(word);
				if (word.size() > 1 && word[0] == '%')
				{
					if (!textAccumulator.empty())
					{
						notes.push_back("#" + textAccumulator + "#");
						textAccumulator.clear();
					}
					notes.push_back(word.substr(1));
				}
				else
				{
					if (!textAccumulator.empty())
						textAccumulator += " ";
					textAccumulator += word;
				}
			}

			if (!textAccumulator.empty())
				notes.push_back("#" + textAccumulator + "#");
		}

		if (!notes.empty())
		{
			f32 duration = rCtx.getFloat("time", 0.0f);
			rCtx.world.showNoteBubble(rCtx.pGlyph, notes, duration);
			retVal = true;
		}
		return retVal;
	}

	bool cmdLog(CommandContext& rCtx)
	{
		bool retVal = true;
		std::string message;
		for (usize i = 0; i < rCtx.args.size(); ++i)
		{
			if (!message.empty())
				message += " ";
			message += unescapeScriptString(rCtx.args[i]);
		}
		std::cout << "[Script] " << message << std::endl;
		return retVal;
	}
} // namespace

std::string unformatCode(const std::string& rScript)
{
	std::string retVal;
	std::vector<std::string> statements = splitScriptStatements(rScript);
	for (usize i = 0; i < statements.size(); ++i)
	{
		if (!retVal.empty())
			retVal += " ";
		retVal += trim(statements[i]);
		retVal += ";";
	}
	return retVal;
}

std::string formatCode(const std::string& rScript)
{
	std::string retVal;
	std::vector<std::string> statements = splitScriptStatements(rScript);
	i32 indent = 0;
	for (usize i = 0; i < statements.size(); ++i)
	{
		std::string line = trim(statements[i]);
		bool dedentBefore = startsWithKeyword(line, "elseif") || startsWithKeyword(line, "else") || startsWithKeyword(line, "endif") ||
		                    startsWithKeyword(line, "endwhile");
		if (dedentBefore)
			indent = std::max(0, indent - 1);

		for (i32 j = 0; j < indent; ++j)
			retVal += "\t";
		retVal += line;
		retVal += ";";
		if (i + 1 < statements.size())
			retVal += "\n";

		bool indentAfter = startsWithKeyword(line, "if") || startsWithKeyword(line, "while") || startsWithKeyword(line, "elseif") ||
		                   startsWithKeyword(line, "else");
		if (indentAfter)
			++indent;
	}
	return retVal;
}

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
	return commands.find(toLower(rName)) != commands.end();
}

bool CommandRegistry::validateScript(const std::string& rScript, std::vector<std::string>& rOutErrors, std::vector<std::string>& rOutWarnings) const
{
	rOutErrors.clear();
	rOutWarnings.clear();

	std::vector<std::string> statements = splitScriptStatements(rScript);
	std::vector<char> blockStack;

	for (const std::string& rLine : statements)
	{
		if (startsWithKeyword(rLine, "rem"))
		{
		}
		else if (hasInvalidDoubleQuoteDelimiter(rLine))
		{
			rOutErrors.push_back("Double-quote string delimiters are not supported: " + rLine);
		}
		else if (startsWithKeyword(rLine, "if"))
		{
			blockStack.push_back('I');
			if (extractKeywordPayload(rLine, "if").empty())
				rOutErrors.push_back("Missing IF condition: " + rLine);
		}
		else if (startsWithKeyword(rLine, "elseif"))
		{
			if (blockStack.empty() || blockStack.back() != 'I')
				rOutErrors.push_back("Unexpected ELSEIF outside IF block: " + rLine);
			if (extractKeywordPayload(rLine, "elseif").empty())
				rOutErrors.push_back("Missing ELSEIF condition: " + rLine);
		}
		else if (startsWithKeyword(rLine, "else"))
		{
			if (blockStack.empty() || blockStack.back() != 'I')
				rOutErrors.push_back("Unexpected ELSE outside IF block: " + rLine);
			if (!extractKeywordPayload(rLine, "else").empty())
				rOutErrors.push_back("ELSE cannot have a condition (use ELSEIF): " + rLine);
		}
		else if (startsWithKeyword(rLine, "endif"))
		{
			if (blockStack.empty() || blockStack.back() != 'I')
				rOutErrors.push_back("Unexpected ENDIF without matching IF: " + rLine);
			else
				blockStack.pop_back();
		}
		else if (startsWithKeyword(rLine, "while"))
		{
			blockStack.push_back('W');
			if (extractKeywordPayload(rLine, "while").empty())
				rOutErrors.push_back("Missing WHILE condition: " + rLine);
		}
		else if (startsWithKeyword(rLine, "endwhile"))
		{
			if (blockStack.empty() || blockStack.back() != 'W')
				rOutErrors.push_back("Unexpected ENDWHILE without matching WHILE: " + rLine);
			else
				blockStack.pop_back();
		}
		else if (!isAssignmentStatement(rLine))
		{
			std::string commandPart;
			std::unordered_map<std::string, std::string> optionKv;
			std::string optionError;
			if (!parseOptionsBlock(rLine, commandPart, optionKv, optionError))
				rOutErrors.push_back(optionError + " (" + rLine + ")");
			else
			{
				std::vector<std::string> tokens = splitTokensPreservingQuotes(commandPart);
				if (!tokens.empty())
				{
					bool inlineOptFound = false;
					for (usize i = 1; i < tokens.size() && !inlineOptFound; ++i)
					{
						if (tokens[i].find('=') != std::string::npos && !isQuotedString(tokens[i]))
						{
							rOutErrors.push_back("Inline key=value options are not supported; use { key=value }: " + rLine);
							inlineOptFound = true;
						}
					}

					std::string cmdName = tokens[0];
					std::string objectName;
					std::string memberName;
					if (splitReference(tokens[0], objectName, memberName))
						cmdName = memberName;

					if (!hasCommand(cmdName))
						rOutWarnings.push_back("Unknown command '" + cmdName + "' in: " + rLine);
				}
			}
		}
	}

	for (char openBlock : blockStack)
		rOutErrors.push_back(openBlock == 'I' ? "Missing ENDIF for IF block." : "Missing ENDWHILE for WHILE block.");

	return rOutErrors.empty();
}

bool CommandRegistry::execute(const std::string& rCommandLine, World& rWorld, observer_ptr<Glyph> pGlyph, observer_ptr<GlyphContainer> pLocation, i32 numTaps, observer_ptr<Glyph> pDroppedGlyph) const
{
	bool anyExecuted = false;
	observer_ptr<GlyphContainer> pEffectiveLoc = pLocation ? pLocation : (pGlyph ? pGlyph->getLocation() : nullptr);
	auto invokeCommand = [this, &rWorld, numTaps, pDroppedGlyph](observer_ptr<Glyph> pTargetGlyph, observer_ptr<GlyphContainer> pTargetLoc, const std::string& rCommandName, std::vector<std::string> args,
	                         std::unordered_map<std::string, std::string> kwargs) {
		bool retVal = false;
		std::string lowered = toLower(rCommandName);
		auto it = commands.find(lowered);
		if (it != commands.end())
		{
			CommandContext ctx{ rWorld, pTargetGlyph, pTargetLoc, std::move(args), std::move(kwargs), numTaps, pDroppedGlyph };
			retVal = it->second(ctx);
		}
		else
		{
			std::cerr << "[Commands] Unknown command: " << rCommandName << std::endl;
		}
		return retVal;
	};

	MiniInterpreter interpreter{ rWorld, pGlyph, pEffectiveLoc, pDroppedGlyph, numTaps, invokeCommand, {} };
	anyExecuted = interpreter.execute(rCommandLine);
	return anyExecuted;
}

bool CommandRegistry::execute(const std::string& rCommandLine, World& rWorld, Glyph& rGlyph, i32 numTaps, observer_ptr<Glyph> pDroppedGlyph) const
{
	return execute(rCommandLine, rWorld, &rGlyph, rGlyph.getLocation(), numTaps, pDroppedGlyph);
}

void CommandRegistry::registerDefaultCommands()
{
	registerCommand("go", cmdGo);
	registerCommand("load", cmdLoad);
	registerCommand("toggle", cmdToggle);
	registerCommand("moverelative", cmdMoveRelative);
	registerCommand("move", cmdMove);
	registerCommand("resize", cmdResize);
	registerCommand("take", cmdTake);
	registerCommand("give", cmdGive);
	registerCommand("ontap", cmdOnTap);
	registerCommand("ondrop", cmdOnDrop);
	registerCommand("play", cmdPlay);
	registerCommand("playtheme", cmdPlayTheme);
	registerCommand("shownote", cmdShowNote);
	registerCommand("log", cmdLog);
}
