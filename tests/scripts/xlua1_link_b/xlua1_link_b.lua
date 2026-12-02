-- Datarefs that one XLua 1 script creates and other scripts find. This script creates them. The script
-- xlua1_link_a loads before it, and the script xlua1_link_c loads after it.
--
-- Frame 4: the script checks the values that the other two scripts wrote at frame 2, and writes
--          XLUATEST xlua1_link_b: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_link_b: FAIL " .. what)
	end
end

shared_number = create_dataref("xluatest/link/number", "number", function() end)
shared_array = create_dataref("xluatest/link/array", "array[3]", function() end)
shared_text = create_dataref("xluatest/link/text", "string", function() end)
shared_number = 10
shared_array[0] = 1
shared_array[1] = 2
shared_array[2] = 3
shared_text = "from b"

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 4 then
		check("a script that loaded before writes a number", shared_number == 20)
		check("a script that loaded before writes an array element", shared_array[0] == 100)
		check("a script that loaded after writes an array element", shared_array[2] == 300)
		check("a script that loaded after writes a string", shared_text == "from c")
		print("XLUATEST xlua1_link_b: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
