// The XLua 1 callouts that X-Plane events cause: the aircraft load and unload, a new flight, a crash, the
// physics frames, the replay and the pause.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMDataAccess.h"
#include "XPLMPlugin.h"

#include <catch2/catch_amalgamated.hpp>

#include <string>

namespace {

float callout(char const* name)
{
	std::string const dataref = std::string("xluatest/callouts/") + name;
	XPLMDataRef ref = XPLMFindDataRef(dataref.c_str());
	INFO("dataref " << dataref);
	REQUIRE(ref != nullptr);
	return XPLMGetDataf(ref);
}

} // namespace

TEST_CASE("XLua 1 callouts follow the aircraft and flight events")
{
	xlua_plugin xlua({ "xlua1_callouts" });
	xlua.start();
	CHECK(callout("aircraft_load") == 1);
	CHECK(callout("flight_start") == 1);

	xlua.run_frames(3);
	CHECK(callout("before_physics") == 3);
	CHECK(callout("after_physics") == 3);
	CHECK(callout("after_replay") == 0);
	CHECK(callout("in_replay_in_after_physics") == 0);
	CHECK(callout("sim_period") == Catch::Approx(0.05));

	// In a replay, after_replay runs in place of the two physics callouts, and IN_REPLAY is 1.
	fake::set_replay(true);
	xlua.run_frames(2);
	CHECK(callout("after_replay") == 2);
	CHECK(callout("in_replay_in_after_replay") == 1);
	CHECK(callout("before_physics") == 3);
	CHECK(callout("after_physics") == 3);
	fake::set_replay(false);

	// While the sim is paused, the frame period is zero and no physics callout runs.
	fake::run_frame(0);
	fake::run_frame(0);
	CHECK(callout("before_physics") == 3);
	CHECK(callout("after_physics") == 3);
	xlua.run_frames(1);
	CHECK(callout("after_physics") == 4);

	xlua.send_message(XPLM_MSG_PLANE_CRASHED);
	CHECK(callout("flight_crash") == 1);

	// A new flight with the same aircraft starts a flight again, but does not load the aircraft again.
	xlua.send_message(XPLM_MSG_AIRPORT_LOADED);
	CHECK(callout("flight_start") == 2);
	CHECK(callout("aircraft_load") == 1);

	xlua.send_message(XPLM_MSG_PLANE_UNLOADED);
	CHECK(callout("aircraft_unload") == 1);

	xlua.finish();
}
