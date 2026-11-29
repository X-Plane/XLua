// Error reports from callbacks.

#include "host.h"
#include "fake_xplm.h"

#include <catch2/catch_amalgamated.hpp>

#include <string>

TEST_CASE("An error in a dataref accessor that runs inside a Lua call shows its message")
{
	xlua_plugin xlua({ "error_in_accessor" });
	xlua.start();
	xlua.run_frames(5);
	INFO(fake::log());
	CHECK(fake::log_count("XLUATEST error_in_accessor: the read gave 0") == 1);
	CHECK(fake::log_count("this accessor fails on purpose") > 0);
	CHECK(fake::log_count("error in error handling") == 0);
	xlua.finish();
}

namespace {

// The traceback handler logs the message of the error, and then the traceback on the next line.
void check_traceback(char const* message)
{
	CHECK(fake::log_count(std::string(message) + "\nstack traceback:") > 0);
}

} // namespace

TEST_CASE("An error in an XLua 2 command handler or timer or window draw shows its traceback")
{
	xlua_plugin xlua({ "callback_traceback" });
	xlua.start();
	REQUIRE(fake::command_once("xluatest/callback_traceback/command"));
	xlua.run_frames(5);
	fake::draw_windows();
	INFO(fake::log());
	check_traceback("the command handler fails on purpose");
	check_traceback("the timer fails on purpose");
	check_traceback("the window draw fails on purpose");
	xlua.finish();
}

TEST_CASE("An error in an XLua 1 command handler shows its traceback, and an error in a timer shows its message")
{
	xlua_plugin xlua({ "callback_traceback_v1" });
	xlua.start();
	REQUIRE(fake::command_once("xluatest/callback_traceback_v1/command"));
	xlua.run_frames(5);
	INFO(fake::log());
	check_traceback("the XLua 1 command handler fails on purpose");
	CHECK(fake::log_count("the XLua 1 timer fails on purpose") > 0);
	xlua.finish();
}
