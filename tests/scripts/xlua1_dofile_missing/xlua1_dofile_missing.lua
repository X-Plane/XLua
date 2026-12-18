-- XLua 1 dofile with a file that does not exist: dofile gives a Lua error that names the file. The script
-- catches the error, so it starts and runs its callouts.

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_dofile_missing: FAIL " .. what)
	end
end

local ok, err = pcall(dofile, "missing.lua")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("dofile of a missing file is an error", not ok)
		check("the error names the file", string.find(tostring(err), "missing.lua", 1, true) ~= nil)
		print("XLUATEST xlua1_dofile_missing: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
