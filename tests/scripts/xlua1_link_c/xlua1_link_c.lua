-- Datarefs that one XLua 1 script creates and other scripts find. This script finds the datarefs of the
-- script xlua1_link_b, and loads after it.
--
-- Frame 1: the script checks the values that xlua1_link_b set. All finders check before any of them writes.
-- Frame 2: the script writes into the datarefs, and writes
--          XLUATEST xlua1_link_c: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_link_c: FAIL " .. what)
	end
end

shared_number = find_dataref("xluatest/link/number")
shared_array = find_dataref("xluatest/link/array")
shared_text = find_dataref("xluatest/link/text")
shared_element = find_dataref("xluatest/link/array[1]")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("a number of another script", shared_number == 10)
		check("an array of another script", shared_array[0] == 1 and shared_array[2] == 3)
		check("an array element of another script, found by its name", shared_element == 2)
		check("a string of another script", shared_text == "from b")
	elseif frames == 2 then
		shared_array[2] = 300
		shared_text = "from c"
		print("XLUATEST xlua1_link_c: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
