-- The XLua 1 helper functions that the other XLua 1 tests do not use: get_timer_remaining, stop_timer and
-- is_timer_scheduled of a function with no timer, make_prop, real_table, print and dump.
--
-- Frame 5: the script checks the helpers, and writes
--          XLUATEST xlua1_helpers: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_helpers: FAIL " .. what)
	end
end

function later() end
function never() end

-- make_prop makes a global that calls __get when the script reads it, and __set when the script writes it.
prop_value = 0
make_prop("answer", {
	__get = function(self) return 42 end,
	__set = function(self, v) prop_value = v end,
})

-- real_table keeps a global table as a plain Lua table.
real_table("plain", { 10, 20, 30 })

function flight_start()
	run_after_time(later, 1.0)
end

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 5 then
		-- 5 frames of 0.05 seconds after flight_start.
		local left = get_timer_remaining(later)
		check("get_timer_remaining of a scheduled timer", left > 0.7 and left < 0.8)
		stop_timer(later)
		check("get_timer_remaining of a stopped timer is -1", get_timer_remaining(later) == -1)
		check("get_timer_remaining of a function with no timer is 0", get_timer_remaining(never) == 0)
		check("is_timer_scheduled of a function with no timer", is_timer_scheduled(never) == false)
		check("stop_timer of a function with no timer is not an error", pcall(stop_timer, never))

		check("make_prop calls __get", answer == 42)
		answer = 7
		check("make_prop calls __set", prop_value == 7)

		table.insert(plain, 40)
		local sum = 0
		for _, v in ipairs(plain) do sum = sum + v end
		check("real_table keeps a plain table", getmetatable(plain) == nil and #plain == 4 and sum == 100)

		check("dump writes the keys and values of a table", string.find(dump({ a = 1 }), '["a"] = 1', 1, true) ~= nil)
		print(nil, true, 1.5, "text", {})
		print("XLUATEST xlua1_helpers: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
