// The Lua interpreter of a module.

#include "host.h"
#include "fake_xplm.h"

#include "module.h"

#include <catch2/catch_amalgamated.hpp>

namespace {

// After a script starts, the Lua stack of its interpreter holds only the error handler of the module.
void check_stack_after_start(char const* script)
{
	module_host host({ script });
	module* m = host.load(script);
	lua_State* L = m->get_interp();
	CHECK(lua_gettop(L) == module::debug_proc_from_interp(L));
	host.finish();
}

} // namespace

TEST_CASE("After a script starts its Lua stack holds only the error handler")
{
	check_stack_after_start("second_script");
}

TEST_CASE("After a script returns a value that is not a boolean its Lua stack holds only the error handler")
{
	check_stack_after_start("enable_not_boolean");
	CHECK(fake::log_count("XPluginEnable did not return a boolean") == 1);
}
