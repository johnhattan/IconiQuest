#pragma once
/*
 * FontAwesomeIcons
 *
 * Read-only name-to-codepoint lookup for Font Awesome 5.15.4 Pro icons.
 * Backed by a sorted constexpr table in FontAwesomeIcons.cpp (zero startup
 * heap allocations, O(log N) lookup).
 */

#include "pch.hpp"

namespace FontAwesome
{
	bool findIcon(std::string_view name, u32& rOutCodepoint);
	bool hasIcon(std::string_view name);
} // namespace FontAwesome
