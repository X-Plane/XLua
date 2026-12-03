// KEEP IN SYNC WITH XPLMStore.xml: this hand-written body backs the
// lua_impl="external" XPLMStoreLoadFile declaration there. A missing/renamed
// impl fails the link — but the XML's params/return/desc (which become the
// published EmmyLua docs) are NOT checked, so if you change what this function
// takes or returns, update the XML too or the docs silently go stale.
//
// Registered as XLuaStoreLoadFile via the generated XLua_Register_glue.cpp.
// Returns the file contents as a Lua string (or nil + error code).

#include <XPLMStore.h>

#include <string>

extern "C" {
	#include <lauxlib.h>
}

extern "C" int XLuaStoreLoadFile(lua_State* L)
{
	char const* path = luaL_checkstring(L, 1);

	// The receiver only copies: a Lua API call there could longjmp out through X-Plane.
	std::string contents;
	int res = XPLMStoreLoadFile(path, [](void const* data, int size, void* refcon) {
		static_cast<std::string*>(refcon)->assign(static_cast<char const*>(data), static_cast<size_t>(size));
	}, &contents);
	if (res != 1)
	{
		lua_pushnil(L);
		lua_pushinteger(L, res);
		return 2;
	}

	lua_pushlstring(L, contents.data(), contents.size());
	return 1;
}
