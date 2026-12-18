-- XLua 1 command objects for a command that does not exist: once, start and stop give an error that names
-- the command.
--
-- Frame 1: the script checks the errors, and writes
--          XLUATEST xlua1_missing_command: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_missing_command: FAIL " .. what)
	end
end

local function error_of(f)
	local ok, err = pcall(f)
	return (not ok) and tostring(err) or ""
end

missing = find_command("xluatest/missing/command")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		for _, name in ipairs({ "once", "start", "stop" }) do
			local err = error_of(function() missing[name](missing) end)
			check(name .. " gives an error that names the command (" .. err .. ")",
				string.find(err, "Unable to find command: xluatest/missing/command", 1, true) ~= nil)
		end
		print("XLUATEST xlua1_missing_command: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
