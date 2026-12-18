-- XLua 1 dofile with a file that has a syntax error: dofile gives an error that names the file. The script
-- catches the error, so it starts and runs its callouts.
--
-- Frame 1: the script checks the error, and writes
--          XLUATEST xlua1_dofile_syntax: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_dofile_syntax: FAIL " .. what)
	end
end

local ok, err = pcall(dofile, "broken.lua")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("dofile of a file with a syntax error is an error", not ok)
		check("the error names the file (" .. tostring(err) .. ")",
			string.find(tostring(err), "unable to load the file 'broken.lua'", 1, true) ~= nil)
		print("XLUATEST xlua1_dofile_syntax: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
