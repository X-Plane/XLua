// XLua timers.

#include "host.h"
#include "fake_xplm.h"

#include <catch2/catch_amalgamated.hpp>

// XLua erases a one-shot timer when it fires, but the script keeps its handle. A query of the time left
// must not read the erased timer. A timer that is gone is not scheduled, so the result is -1 and the log
// gets no error.
TEST_CASE("The time left of a one-shot timer that fired is -1")
{
	xlua_plugin xlua({ "timer_remaining" });
	xlua.start();
	xlua.run_frames(25);
	check_script_result("timer_remaining", 2);
	CHECK(fake::log_count("unknown timer") == 0);
	xlua.finish();
}
