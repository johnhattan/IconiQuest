#pragma once
/*
 * Tests
 *
 * Headless engine verification and map-bundle validation routines invoked via
 * `--test` and `--validate-maps`.
 */

#include "pch.hpp"

#include "iqfwd.hpp"

i32 runHeadlessTests(World& rWorld, const std::filesystem::path& rAssetsRoot);
i32 validateAllMaps(const std::filesystem::path& rAssetsRoot);
