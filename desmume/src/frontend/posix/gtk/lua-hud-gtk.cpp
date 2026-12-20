// SPDX-License-Identifier: GPL-2.0-or-later
// GTK3 runs one explicitly selected, trusted script on the emulation thread.
#include "lua-hud-gtk.h"

#include <cstdio>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include "lua-hud.h"
#include "lua-hud-bindings.h"
#include "NDSSystem.h"
#include "MMU.h"

namespace gtk_lua_hud {
namespace {
lua_State *state = nullptr;
lua_hud::Frame frame;
const char *const afterKey = "desmume.after";
const char *const drawKey = "desmume.draw";

int setCallback(lua_State *L, const char *key)
{
	if (!lua_isnoneornil(L, 1))
		luaL_checktype(L, 1, LUA_TFUNCTION);
	lua_settop(L, 1);
	lua_getfield(L, LUA_REGISTRYINDEX, key);
	lua_pushvalue(L, 1);
	lua_setfield(L, LUA_REGISTRYINDEX, key);
	return 1; // Previous callback, as in the Windows frontend.
}

int registerAfter(lua_State *L) { return setCallback(L, afterKey); }
int registerDraw(lua_State *L) { return setCallback(L, drawKey); }

// Limit script addresses to DS main RAM. Check before narrowing to u32 so
// bad pointers during game transitions cannot wrap to an unrelated address.
bool inMainRam(lua_Integer address, int bytes)
{
	return address >= 0x02000000 && address <= 0x02400000 - bytes;
}

template<typename T>
int readMemory(lua_State *L)
{
	const lua_Integer address = luaL_checkinteger(L, 1);
	T value = 0;
	if (inMainRam(address, sizeof(T)))
	{
		if (sizeof(T) == 1) value = (T)_MMU_read08<ARMCPU_ARM9>(address);
		if (sizeof(T) == 2) value = (T)_MMU_read16<ARMCPU_ARM9>(address);
		if (sizeof(T) == 4) value = (T)_MMU_read32<ARMCPU_ARM9>(address);
	}
	lua_pushinteger(L, value);
	return 1;
}

template<typename T>
int writeMemory(lua_State *L)
{
	const lua_Integer address = luaL_checkinteger(L, 1);
	const T value = (T)luaL_checkinteger(L, 2);
	if (inMainRam(address, sizeof(T)))
	{
		if (sizeof(T) == 1) _MMU_write08<ARMCPU_ARM9>(address, value);
		if (sizeof(T) == 2) _MMU_write16<ARMCPU_ARM9>(address, value);
		if (sizeof(T) == 4) _MMU_write32<ARMCPU_ARM9>(address, value);
	}
	return 0;
}

int joypadGet(lua_State *L)
{
	// Match lua-engine.cpp and the fixed buttonstruct array order.
	static const char *const names[] = {
		"debug", "R", "L", "X", "Y", "A", "B", "start", "select",
		"up", "down", "left", "right", "lid"
	};
	const UserButtons &buttons = NDS_getFinalUserInput().buttons;
	lua_createtable(L, 0, sizeof(names) / sizeof(*names));
	for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
	{
		lua_pushboolean(L, buttons.array[i]);
		lua_setfield(L, -2, names[i]);
	}
	return 1;
}

int bitAnd(lua_State *L)
{
	u32 result = ~0u;
	for (int i = 1; i <= lua_gettop(L); ++i)
		result &= (u32)luaL_checkinteger(L, i);
	lua_pushinteger(L, (s32)result);
	return 1;
}

int bitRightShift(lua_State *L)
{
	const u32 value = (u32)luaL_checkinteger(L, 1);
	const u32 shift = (u32)luaL_checkinteger(L, 2) & 31;
	lua_pushinteger(L, (s32)(value >> shift));
	return 1;
}

void installBindings(lua_State *L)
{
	static const luaL_Reg memory[] = {
		{"readbyte", readMemory<u8>}, {"readbyteunsigned", readMemory<u8>},
		{"readbytesigned", readMemory<s8>}, {"writebyte", writeMemory<u8>},
		{"readword", readMemory<u16>}, {"readwordunsigned", readMemory<u16>},
		{"readwordsigned", readMemory<s16>}, {"writeword", writeMemory<u16>},
		{"readdword", readMemory<u32>}, {"readdwordunsigned", readMemory<u32>},
		{"readdwordsigned", readMemory<s32>}, {"writedword", writeMemory<u32>},
		{nullptr, nullptr}
	};
	static const luaL_Reg bit[] = {{"band", bitAnd}, {"rshift", bitRightShift}, {nullptr, nullptr}};
	static const luaL_Reg joypad[] = {{"get", joypadGet}, {nullptr, nullptr}};
	static const luaL_Reg emu[] = {{"registerafter", registerAfter}, {nullptr, nullptr}};
	static const luaL_Reg gui[] = {{"register", registerDraw}, {nullptr, nullptr}};
	luaL_newlib(L, memory); lua_setglobal(L, "memory");
	luaL_newlib(L, bit);    lua_setglobal(L, "bit");
	luaL_newlib(L, joypad); lua_setglobal(L, "joypad");
	luaL_newlib(L, emu);    lua_setglobal(L, "emu");
	luaL_newlib(L, gui);    lua_setglobal(L, "gui");
	lua_hud::install(L, frame);
}

void scriptError()
{
	const char *message = lua_tostring(state, -1);
	std::fprintf(stderr, "Lua HUD disabled: %s\n", message ? message : "unknown script error");
	stop();
}
} // namespace

void start(const char *script)
{
	stop();
	if (!script || !*script)
		return;
	state = luaL_newstate();
	if (!state)
	{
		std::fprintf(stderr, "Lua HUD disabled: cannot allocate Lua state\n");
		return;
	}
	luaL_openlibs(state);
	installBindings(state);
	if (luaL_loadfilex(state, script, "t") != LUA_OK || lua_pcall(state, 0, 0, 0) != LUA_OK)
		scriptError();
}

void stop()
{
	if (state)
		lua_close(state);
	state = nullptr;
	frame.clear();
}

bool active()
{
	return state != nullptr;
}

void afterFrame()
{
	if (!state)
		return;
	frame.clear();
	if (lua_getfield(state, LUA_REGISTRYINDEX, afterKey) == LUA_TNIL)
		lua_pop(state, 1);
	else if (lua_pcall(state, 0, 0, 0) != LUA_OK)
	{
		scriptError();
		return;
	}

	if (lua_getfield(state, LUA_REGISTRYINDEX, drawKey) == LUA_TNIL)
	{
		lua_pop(state, 1);
		return;
	}
	frame.begin();
	const int status = lua_pcall(state, 0, 0, 0);
	frame.end();
	if (status != LUA_OK)
		scriptError();
}

void paint(unsigned char *bgra, int width, int screenHeight)
{
	if (!frame.empty())
		frame.render(bgra, width, screenHeight, width * 4, true);
}
} // namespace gtk_lua_hud
