-- XLua 1 timer shapes that aircraft use: a function that schedules itself again, a timer that stops itself,
-- run_after_time on a timer that is already scheduled, and run_timer with its own delay and repeat.
-- The fake sim runs at 20 frames each second.
--
-- Frame 30: the script checks the counts, and writes
--           XLUATEST xlua1_timers: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_timers: FAIL " .. what)
	end
end

rearm_calls = 0
function rearm()
	rearm_calls = rearm_calls + 1
	run_after_time(rearm, 0.2)
end

self_stop_calls = 0
function self_stop()
	self_stop_calls = self_stop_calls + 1
	if self_stop_calls == 3 then stop_timer(self_stop) end
end

pushed_calls = 0
function pushed() pushed_calls = pushed_calls + 1 end

custom_calls = 0
function custom() custom_calls = custom_calls + 1 end

function flight_start()
	run_after_time(rearm, 0.2)
	run_at_interval(self_stop, 0.1)
	run_after_time(pushed, 0.5)
	-- The first call after 0.5 seconds, then one call each 0.25 seconds.
	run_timer(custom, 0.5, 0.25)
end

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 8 then
		-- A second run_after_time before the timer fires moves it to 0.5 seconds from now.
		run_after_time(pushed, 0.5)
	elseif frames == 12 then
		check("run_after_time again moves the timer", pushed_calls == 0)
	elseif frames == 30 then
		-- 1.5 seconds with a delay of 0.2 seconds. A timer that ran in each frame would run about 30 times.
		check("a function that schedules itself again runs again after each delay", rearm_calls >= 5 and rearm_calls <= 8)
		check("a timer that stops itself does not run again", self_stop_calls == 3)
		check("is_timer_scheduled of a timer that stopped itself", not is_timer_scheduled(self_stop))
		check("the moved timer runs one time", pushed_calls == 1)
		-- Calls at 0.5 seconds, then each 0.25 seconds. A repeat of 0.5 seconds would give 3 calls or fewer.
		check("run_timer uses its delay and its repeat", custom_calls >= 4 and custom_calls <= 5)
		print("XLUATEST xlua1_timers: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
