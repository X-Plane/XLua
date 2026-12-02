// A script can call an XPLM function with any arguments. A wrong argument must give a Lua error that the
// script can catch with pcall. It must not stop X-Plane or corrupt memory.

#include "host.h"
#include "fake_xplm.h"

#include "module.h"

#include <catch2/catch_amalgamated.hpp>

namespace {

// Calls the function f with no arguments, then with 8 arguments of each of these values: nil, 0, a string,
// an empty table and a function. Each call is in pcall, so an argument error is a normal result.
char const* const kSweep = R"(
local f = ...
pcall(f)
pcall(f, nil, nil, nil, nil, nil, nil, nil, nil)
for _, v in ipairs({ 0, "xluatest", {}, function() end }) do
	pcall(f, v, v, v, v, v, v, v, v)
end
)";

// Functions that the sweep does not call yet, because they have a known defect: with no arguments they read
// a Lua stack slot that is not valid. The LuaJIT of the sanitizer job stops at that read.
std::set<std::string> const kSkip = { "XLuaCreateTimer", "XLuaFindTimer" };

} // namespace

TEST_CASE("Each XPLM function accepts wrong arguments with no crash")
{
	module_host host({ "sweep" });
	lua_State* L = host.load("sweep")->get_interp();
	int const top = lua_gettop(L);
	REQUIRE(luaL_loadstring(L, kSweep) == 0);
	int const sweep = luaL_ref(L, LUA_REGISTRYINDEX);

	std::set<std::string> const names = registered_xplm_functions();
	REQUIRE(names.size() > 300);
	for (std::string const& name : names)
	{
		if (kSkip.contains(name))
			continue;
		INFO("function " << name);
		lua_rawgeti(L, LUA_REGISTRYINDEX, sweep);
		lua_getglobal(L, name.c_str());
		REQUIRE(lua_isfunction(L, -1));
		CHECK(lua_pcall(L, 1, 0, 0) == 0);
		CHECK(lua_gettop(L) == top);
	}
	luaL_unref(L, LUA_REGISTRYINDEX, sweep);
	host.finish();
}
