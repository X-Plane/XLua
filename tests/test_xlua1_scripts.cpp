// XLua 1 script shapes that aircraft use: datarefs shared between scripts, dofile, global tables, timers,
// and XLuaReloadOnFlightChange.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMDataAccess.h"
#include "XPLMPlugin.h"

#include <catch2/catch_amalgamated.hpp>

TEST_CASE("XLua 1 scripts share datarefs in both load orders")
{
	// XLua loads the scripts in the order of their names: a, b, c.
	xlua_plugin xlua({ "xlua1_link_a", "xlua1_link_b", "xlua1_link_c" });
	xlua.start();
	xlua.run_frames(4);
	check_script_result("xlua1_link_a", 4);
	check_script_result("xlua1_link_c", 4);
	check_script_result("xlua1_link_b", 4);
	xlua.finish();
}

TEST_CASE("XLua 1 dofile runs the files of a script in its namespace")
{
	xlua_plugin xlua({ "xlua1_dofile" });
	xlua.start();
	xlua.run_frames(1);
	check_script_result("xlua1_dofile", 7);
	xlua.finish();
}

TEST_CASE("XLua 1 dofile of a missing file is an error that names the file")
{
	xlua_plugin xlua({ "xlua1_dofile_missing" });
	xlua.start();
	xlua.run_frames(1);
	check_script_result("xlua1_dofile_missing", 2);
	xlua.finish();
}

TEST_CASE("XLua 1 global tables keep fields and functions and raw tables stay plain")
{
	xlua_plugin xlua({ "xlua1_namespace" });
	xlua.start();
	xlua.run_frames(1);
	check_script_result("xlua1_namespace", 8);
	xlua.finish();
}

TEST_CASE("XLua 1 timers reschedule and stop themselves as aircraft use them")
{
	xlua_plugin xlua({ "xlua1_timers" });
	xlua.start();
	xlua.run_frames(30);
	check_script_result("xlua1_timers", 6);
	xlua.finish();
}

TEST_CASE("XLuaReloadOnFlightChange reloads the plugin at a new flight and not at the first one")
{
	xlua_plugin xlua({ "xlua1_reload" });
	xlua.start();
	xlua.run_frames(1);
	CHECK(fake::reload_calls() == 0);
	XPLMDataRef starts = XPLMFindDataRef("xluatest/reload/flight_start");
	REQUIRE(starts != nullptr);
	CHECK(XPLMGetDataf(starts) == 1);

	// A new flight with the same aircraft asks XPLM to reload the plugin, in place of the flight_start callout.
	xlua.send_message(XPLM_MSG_AIRPORT_LOADED);
	CHECK(fake::reload_calls() == 1);
	CHECK(XPLMGetDataf(starts) == 1);
	xlua.finish();
}

TEST_CASE("Without XLuaReloadOnFlightChange a new flight does not reload the plugin")
{
	xlua_plugin xlua({ "start_v1" });
	xlua.start();
	xlua.run_frames(1);
	xlua.send_message(XPLM_MSG_AIRPORT_LOADED);
	CHECK(fake::reload_calls() == 0);
	xlua.finish();
}

TEST_CASE("XLua 1 helper functions work as documented")
{
	xlua_plugin xlua({ "xlua1_helpers" });
	xlua.start();
	xlua.run_frames(5);
	check_script_result("xlua1_helpers", 9);
	// print writes each value with its type name for the values that have no text.
	CHECK(fake::log_count("(nil) true 1.5 text (table) ") == 1);
	xlua.finish();
}

TEST_CASE("XLua 1 dofile of a file with a syntax error is an error that names the file")
{
	xlua_plugin xlua({ "xlua1_dofile_syntax" });
	xlua.start();
	xlua.run_frames(1);
	check_script_result("xlua1_dofile_syntax", 2);
	// The log also has the syntax error itself.
	CHECK(fake::log_count("broken.lua:") >= 1);
	xlua.finish();
}
