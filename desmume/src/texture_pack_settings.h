// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <string>

namespace nds_pack {
struct Settings
{
	bool packEnabled, dumpEnabled;
	std::string packPath, dumpPath; // UTF-8, kept while disabled for this session
};

struct Stats
{
	std::size_t loaded, residentBytes, captured;
	bool pending;
};

// Thread-safe snapshots. Paths reflect the most recently accepted request.
Settings settings();
Stats stats();
// Each accepted request reloads the cache on the next software-rendered frame.
bool apply(const Settings &request, std::string &error);
}
