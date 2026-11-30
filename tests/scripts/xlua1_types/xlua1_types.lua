-- XLua 1 datarefs of each type: the datarefs of another plugin, which the script reads and writes, and the
-- datarefs of the script, which the test reads and writes through XPLM.
--
-- Frame 2: the script checks the datarefs of the other plugin, writes new values into them, and sets
--          xluatest/xlua1types/number. The test then checks the values and writes the array and the string
--          of the script.
-- Frame 4: the script checks what the test wrote, and writes
--          XLUATEST xlua1_types: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_types: FAIL " .. what)
	end
end

other_int = find_dataref("xluatest/other/int")
other_double = find_dataref("xluatest/other/double")
other_ints = find_dataref("xluatest/other/ints")
other_bytes = find_dataref("xluatest/other/bytes")

writes = 0
number = create_dataref("xluatest/xlua1types/number", "number")
array = create_dataref("xluatest/xlua1types/array", "array[3]", function() writes = writes + 1 end)
text = create_dataref("xluatest/xlua1types/text", "string", function() writes = writes + 1 end)

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 2 then
		check("an int dataref of another plugin", other_int == 3)
		check("a double dataref of another plugin", other_double == 2.5)
		check("an int array dataref of another plugin", other_ints[0] == 10 and other_ints[3] == 40)
		check("a data dataref of another plugin", other_bytes == "abc")
		other_int = 4
		other_double = 3.5
		other_ints[2] = 33
		other_bytes = "xyz"
		number = 9.5
	elseif frames == 4 then
		check("an int array write through XPLM", array[0] == 1 and array[1] == 2 and array[2] == 3)
		check("a string write through XPLM", text == "set")
		check("each write through XPLM calls the handler", writes == 2)
		print("XLUATEST xlua1_types: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
