-- Array datarefs of another plugin that XLua did not find when the script loaded. The script gives each one
-- a whole table: the first one after a read, the second one with no read before. Then it finds the first one
-- again and gives it a number. Neither changes the values. The test checks the values in the other plugin.

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_late_array: FAIL " .. what)
	end
end

late_floats = find_dataref("xluatest/other/late_floats")
late_unread = find_dataref("xluatest/other/late_unread")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("the array reads before the assignment", late_floats[0] == 5)
		late_floats = { 50, 60 }
		check("the array reads the assigned table", late_floats[0] == 50 and late_floats[1] == 60)
		late_unread = { 70 }
		late_floats = find_dataref("xluatest/other/late_floats")
		check("a number assigned to the array is not an error", pcall(function() late_floats = 0 end))
		print("XLUATEST xlua1_late_array: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
