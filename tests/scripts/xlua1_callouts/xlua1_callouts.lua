-- XLua 1 callouts: the script counts each callout in a dataref, so that the test can see which callouts
-- X-Plane events cause. It also keeps the IN_REPLAY and SIM_PERIOD values that the callouts saw.

aircraft_load_count = create_dataref("xluatest/callouts/aircraft_load", "number")
aircraft_unload_count = create_dataref("xluatest/callouts/aircraft_unload", "number")
flight_start_count = create_dataref("xluatest/callouts/flight_start", "number")
flight_crash_count = create_dataref("xluatest/callouts/flight_crash", "number")
before_physics_count = create_dataref("xluatest/callouts/before_physics", "number")
after_physics_count = create_dataref("xluatest/callouts/after_physics", "number")
after_replay_count = create_dataref("xluatest/callouts/after_replay", "number")
-- IN_REPLAY in the last after_replay and the last after_physics callout.
replay_flag_in_replay = create_dataref("xluatest/callouts/in_replay_in_after_replay", "number")
replay_flag_in_physics = create_dataref("xluatest/callouts/in_replay_in_after_physics", "number")
-- SIM_PERIOD in the last after_physics callout.
period_in_physics = create_dataref("xluatest/callouts/sim_period", "number")
-- -1 until a callout sets them, so that a callout that does not run is not read as zero.
replay_flag_in_replay = -1
replay_flag_in_physics = -1
period_in_physics = -1

function aircraft_load() aircraft_load_count = aircraft_load_count + 1 end
function aircraft_unload() aircraft_unload_count = aircraft_unload_count + 1 end
function flight_start() flight_start_count = flight_start_count + 1 end
function flight_crash() flight_crash_count = flight_crash_count + 1 end
function before_physics() before_physics_count = before_physics_count + 1 end

function after_physics()
	after_physics_count = after_physics_count + 1
	replay_flag_in_physics = IN_REPLAY
	period_in_physics = SIM_PERIOD
end

function after_replay()
	after_replay_count = after_replay_count + 1
	replay_flag_in_replay = IN_REPLAY
end
