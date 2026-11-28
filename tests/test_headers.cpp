// The Lua headers in deploy/include tell script authors and their editors which XPLM functions exist. They
// must name the same functions that XLua registers.

#include <catch2/catch_amalgamated.hpp>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <string>

void add_xplm_to_interp(lua_State* L);

namespace {

// The global functions that the generated glue registers in a new interpreter.
std::set<std::string> registered_functions()
{
	lua_State* L = luaL_newstate();
	add_xplm_to_interp(L);
	std::set<std::string> names;
	lua_pushnil(L);
	while (lua_next(L, LUA_GLOBALSINDEX) != 0)
	{
		if (lua_type(L, -2) == LUA_TSTRING && lua_iscfunction(L, -1))
			names.insert(lua_tostring(L, -2));
		lua_pop(L, 1);
	}
	lua_close(L);
	return names;
}

struct header_names {
	std::set<std::string> functions;	// "---@field <name> fun(" lines in a "---@class _G" block.
	std::set<std::string> classes;		// "---@class <name>" lines.
};

header_names read_headers()
{
	std::regex const class_line(R"(^---@class ([A-Za-z0-9_]+))");
	std::regex const function_line(R"(^---@field ([A-Za-z0-9_]+) fun\()");
	header_names h;
	for (auto const& e : std::filesystem::directory_iterator(XLUA_INCLUDE_DIR))
	{
		if (e.path().extension() != ".lua")
			continue;
		std::ifstream in(e.path());
		std::string line, current_class;
		std::smatch m;
		while (std::getline(in, line))
		{
			if (std::regex_search(line, m, class_line))
			{
				current_class = m[1];
				h.classes.insert(current_class);
			}
			else if (current_class == "_G" && std::regex_search(line, m, function_line))
			{
				h.functions.insert(m[1]);
			}
		}
	}
	return h;
}

} // namespace

TEST_CASE("The Lua headers name each function that XLua registers and no other")
{
	std::set<std::string> const registered = registered_functions();
	header_names const headers = read_headers();
	// A walk that finds nothing would pass, so check that both lists are full.
	REQUIRE(registered.size() > 300);
	REQUIRE(headers.functions.size() > 250);

	for (std::string const& name : headers.functions)
	{
		INFO("The headers name " << name << ", but XLua does not register it.");
		CHECK(registered.contains(name));
	}
	// A function that makes a struct table has the name of the struct, and the headers give it as a class.
	for (std::string const& name : registered)
	{
		INFO("XLua registers " << name << ", but the headers do not name it.");
		CHECK((headers.functions.contains(name) || headers.classes.contains(name)));
	}
}
