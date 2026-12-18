-- XLua 1 dofile: a script splits its code into more files, as many aircraft do. dofile finds the file
-- relative to the folder of the script, and runs it in the namespace of the script, so that the files share
-- their globals.
--
-- Frame 1: the script checks what the other files made, and writes
--          XLUATEST xlua1_dofile: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_dofile: FAIL " .. what)
	end
end

main_value = 7
dofile("helper.lua")
dofile("systems/system.lua")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("a file sees the globals of the script", helper_saw_main_value == 7)
		check("the script sees the globals of a file", helper_value == 5)
		check("the script calls a function of a file", helper_add(2, 3) == 5)
		check("a file in a subfolder runs", system_loaded == true)
		check("a file calls a function of another file", system_result == 50)
		helper_dataref = 9
		check("a dataref that a file made", helper_dataref == 9)
		check("a callout that a file defines runs", system_before_physics_calls > 0)
		print("XLUATEST xlua1_dofile: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
