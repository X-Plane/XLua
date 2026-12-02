-- XLua 1 commands: the phases and durations that command handlers get, the once, start and stop
-- functions of a command object, and wrap_command on a command of another plugin. The test made the commands
-- xluatest/other/count and xluatest/other/wrapped, and counts how often their own handlers run.
--
-- Frame 1: the script fires its own command and the commands of the other plugin one time each.
-- Frame 2: the script holds its own command and xluatest/other/count down.
-- Frame 6: the script releases the two commands, checks the phases, and writes
--          XLUATEST xlua1_commands: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_commands: FAIL " .. what)
	end
end

-- Each record is { phase, duration }. The tables are local, because init.lua changes global tables.
local own_calls = {}
local wrap_before_calls = {}
local wrap_after_calls = {}

local function phases(calls)
	local s = {}
	for i = 1, #calls do s[#s + 1] = tostring(calls[i][1]) end
	return table.concat(s, ",")
end

create_command("xluatest/xlua1cmd/own", "A command of the script", function(phase, duration)
	own_calls[#own_calls + 1] = { phase, duration }
end)

own = find_command("xluatest/xlua1cmd/own")
other = find_command("xluatest/other/count")

wrap_command("xluatest/other/wrapped",
	function(phase, duration) wrap_before_calls[#wrap_before_calls + 1] = { phase, duration } end,
	function(phase, duration) wrap_after_calls[#wrap_after_calls + 1] = { phase, duration } end)

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		own:once()
		check("once runs the begin, continue and end phase", phases(own_calls) == "0,1,2")
		check("once gives the end phase a duration of zero", own_calls[3][2] == 0)
		other:once()

		find_command("xluatest/other/wrapped"):once()
		check("wrap_command runs the before handler in each phase", phases(wrap_before_calls) == "0,1,2")
		check("wrap_command runs the after handler in each phase", phases(wrap_after_calls) == "0,1,2")

		local ok = pcall(function() find_command("xluatest/xlua1cmd/missing"):once() end)
		check("once on a command that does not exist is an error", not ok)
	elseif frames == 2 then
		own_calls = {}
		own:start()
		other:start()
		check("start runs the begin phase and one continue phase", phases(own_calls) == "0,1")
	elseif frames == 6 then
		own:stop()
		other:stop()
		local p = phases(own_calls)
		check("a held command gets a continue phase in each frame, then the end phase", p == "0,1,1,1,1,1,2")

		local rising = true
		for i = 2, #own_calls do
			rising = rising and own_calls[i][2] >= own_calls[i - 1][2]
		end
		check("the duration does not go down while the command is held", rising)
		check("the duration of the end phase is the time that the command was held",
			math.abs(own_calls[#own_calls][2] - 0.2) < 0.001)
		print("XLUATEST xlua1_commands: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
