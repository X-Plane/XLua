-- XLua 1 filter_command: the filter blocks the command xluatest/other/filtered of another plugin while it
-- returns false. The test made the command and counts how often its own handler runs.
--
-- Frame 1: the filter returns false, and the script fires the command.
-- Frame 2: the filter returns true, and the script fires the command again. Then the script writes
--          XLUATEST xlua1_filter: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_filter: FAIL " .. what)
	end
end

filter_allow = false
filter_calls = 0
filter_command("xluatest/other/filtered", function()
	filter_calls = filter_calls + 1
	return filter_allow
end)

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		find_command("xluatest/other/filtered"):once()
		check("the filter runs in the begin and continue phase", filter_calls == 2)
	elseif frames == 2 then
		filter_allow = true
		find_command("xluatest/other/filtered"):once()
		check("the filter runs each time that the command fires", filter_calls == 4)
		print("XLUATEST xlua1_filter: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
