// SPDX-License-Identifier: GPL-2.0-or-later
// Include after the host's Lua C headers. Works with Lua 5.1 and 5.3+.
#ifndef DESMUME_LUA_HUD_BINDINGS_H
#define DESMUME_LUA_HUD_BINDINGS_H

#include <cstring>
#include "lua-hud.h"

namespace lua_hud {
namespace binding {

inline Frame& frame(lua_State* L)
{
    Frame* f = static_cast<Frame*>(lua_touserdata(L, lua_upvalueindex(1)));
    if (!f || !f->active()) luaL_error(L, "draw inside gui.register");
    if (!f->fits(0)) luaL_error(L, "gui.hd frame command limit exceeded");
    return *f;
}

inline double number(lua_State* L, int i, double low = -65536, double high = 65536)
{
    const double n = luaL_checknumber(L, i);
    if (!(n >= low && n <= high)) luaL_error(L, "gui.hd number out of range");
    return n;
}

inline uint32_t color(lua_State* L, int i)
{
    const double n = number(L, i, 0, 4294967295.0);
    if (n != std::floor(n)) luaL_error(L, "expected integer RGBA color");
    return static_cast<uint32_t>(n);
}

inline size_t length(lua_State* L, int i)
{
#if LUA_VERSION_NUM < 502
    return lua_objlen(L, i);
#else
    return lua_rawlen(L, i);
#endif
}

inline Style style(lua_State* L, int index)
{
    Style s;
    if (lua_istable(L, index))
    {
        if (length(L, index) != 5) luaL_error(L, "expected {y0, y1, top, middle, bottom}");
        for (int i = 1; i <= 5; ++i) lua_rawgeti(L, index, i);
        s.fill.start = number(L, -5);
        s.fill.stop = number(L, -4);
        if (s.fill.stop <= s.fill.start) luaL_error(L, "gradient requires y1 > y0");
        s.fill.first = color(L, -3);
        s.fill.middle = color(L, -2);
        s.fill.last = color(L, -1);
        lua_pop(L, 5);
    }
    else if (!lua_isnoneornil(L, index)) s.fill.first = color(L, index);
    if (!lua_isnoneornil(L, index+1)) s.stroke = color(L, index+1);
    if (!lua_isnoneornil(L, index+2)) s.thickness = number(L, index+2, 0.001, 4096);
    return s;
}

inline int canvas(lua_State* L)
{
    Frame& f = frame(L);
    const char* screen = luaL_optstring(L, 3, "top");
    if (std::strcmp(screen, "top") && std::strcmp(screen, "bottom"))
        return luaL_error(L, "screen must be 'top' or 'bottom'");
    Canvas c;
    c.width = number(L, 1, 1);
    c.height = number(L, 2, 1);
    c.bottom = !std::strcmp(screen, "bottom");
    f.setCanvas(c);
    return 0;
}

inline int line(lua_State* L)
{
    Frame& f = frame(L);
    Style s;
    s.stroke = color(L, 5);
    if (!lua_isnoneornil(L, 6)) s.thickness = number(L, 6, 0.001, 4096);
    f.add(Command::Line, s, number(L, 1), number(L, 2), number(L, 3), number(L, 4));
    return 0;
}

template<Command::Shape shape>
int shapeAt(lua_State* L)
{
    Frame& f = frame(L);
    const double radius = shape == Command::Rect && !lua_isnoneornil(L, 8)
                        ? number(L, 8, 0) : 0;
    const Style s = style(L, 5);
    f.add(shape, s, number(L, 1), number(L, 2), number(L, 3, 0), number(L, 4, 0), radius);
    return 0;
}

inline int path(lua_State* L)
{
    Frame& f = frame(L);
    luaL_checktype(L, 1, LUA_TTABLE);
    const size_t count = length(L, 1);
    if (!count || count > 256) return luaL_error(L, "expected 1 to 256 contours");
    const Style s = style(L, 2);

    // Check the entire path before mutating the command list. Lua 5.1 errors
    // use longjmp, so do not allocate temporary C++ containers here.
    size_t vertices = 0;
    for (size_t i = 1; i <= count; ++i)
    {
        lua_rawgeti(L, 1, int(i));
        luaL_checktype(L, -1, LUA_TTABLE);
        const size_t n = length(L, -1);
        if (n < 6 || n % 2 || n > 131072 || !f.fits(vertices + n/2))
            return luaL_error(L, "expected coordinate pairs for 3+ points within the frame limit");
        for (size_t j = 1; j <= n; ++j)
        {
            lua_rawgeti(L, -1, int(j));
            number(L, -1);
            lua_pop(L, 1);
        }
        vertices += n/2;
        lua_pop(L, 1);
    }

    f.add(Command::Path, s, 0, 0, 0, 0);
    for (size_t i = 1; i <= count; ++i)
    {
        lua_rawgeti(L, 1, int(i));
        const size_t n = length(L, -1);
        for (size_t j = 1; j <= n; j += 2)
        {
            lua_rawgeti(L, -1, int(j));
            lua_rawgeti(L, -2, int(j+1));
            f.vertex(lua_tonumber(L, -2), lua_tonumber(L, -1), j == 1);
            lua_pop(L, 2);
        }
        lua_pop(L, 1);
    }
    return 0;
}

} // namespace binding

inline void install(lua_State* L, Frame& frame)
{
    lua_getglobal(L, "gui");
    lua_newtable(L);
    lua_pushinteger(L, 1);
    lua_setfield(L, -2, "version");
    const struct { const char* name; lua_CFunction fn; } functions[] = {
        {"canvas", binding::canvas}, {"line", binding::line},
        {"rect", binding::shapeAt<Command::Rect>}, {"ellipse", binding::shapeAt<Command::Ellipse>},
        {"path", binding::path}
    };
    for (const auto& entry : functions)
    {
        lua_pushlightuserdata(L, &frame);
        lua_pushcclosure(L, entry.fn, 1);
        lua_setfield(L, -2, entry.name);
    }
    lua_setfield(L, -2, "hd");
    lua_pop(L, 1);
}

} // namespace lua_hud
#endif
