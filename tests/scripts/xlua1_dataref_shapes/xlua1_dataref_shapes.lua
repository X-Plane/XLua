-- XLua 1 dataref shapes that aircraft use, other than the ones in xlua1_api and xlua1_types:
--   - an element of an array dataref, found with the name "<array>[<index>]";
--   - the float and float array datarefs of another plugin;
--   - the assignment of a whole Lua table to an array dataref;
--   - datarefs that another plugin registers after the script loads, but before the aircraft loads;
--   - a dataref that nobody registers.
-- The test registers the datarefs of the other plugin, writes into the datarefs of the script through
-- XPLM, and checks the values that the script wrote.
--
-- Frame 1: the script checks what it reads, and writes into the datarefs.
-- Frame 3: the script checks what the test wrote, and writes
--          XLUATEST xlua1_dataref_shapes: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_dataref_shapes: FAIL " .. what)
	end
end

-- The datarefs of the other plugin. The test registers them before the script loads.
other_float = find_dataref("xluatest/other/float")
other_floats = find_dataref("xluatest/other/floats")
other_float_2 = find_dataref("xluatest/other/floats[2]")
other_int_1 = find_dataref("xluatest/other/ints[1]")
other_ints = find_dataref("xluatest/other/ints")

-- The test registers these after the script loads, and before the aircraft loads.
late_number = find_dataref("xluatest/other/late_number")
late_floats = find_dataref("xluatest/other/late_floats")
late_float_1 = find_dataref("xluatest/other/late_floats[1]")

-- Nobody registers this one.
missing = find_dataref("xluatest/other/missing")

-- The datarefs of the script.
writes = 0
number = create_dataref("xluatest/shapes/number", "number", function() writes = writes + 1 end)
array = create_dataref("xluatest/shapes/array", "array[4]", function() writes = writes + 1 end)
whole = create_dataref("xluatest/shapes/whole", "array[4]")

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("a float dataref of another plugin", other_float == 1.5)
		check("a float array dataref of another plugin", other_floats[0] == 10 and other_floats[3] == 13)
		check("an element of a float array, found by its name", other_float_2 == 12)
		check("an element of an int array, found by its name", other_int_1 == 21)
		check("a number that another plugin registered late", late_number == 42)
		check("an array that another plugin registered late", late_floats[0] == 5 and late_floats[2] == 7)
		check("an element of an array that another plugin registered late", late_float_1 == 6)
		check("a dataref that nobody registered reads as zero", missing == 0)
		check("a write to a dataref that nobody registered is an error", not pcall(function() missing = 1 end))

		other_float = 2.5
		other_floats[1] = 111
		other_float_2 = 112
		other_int_1 = 221
		late_number = 43
		late_float_1 = 66

		-- The assignment of a whole table writes from the first element.
		whole = { 5, 6, 7, 8 }
		check("a whole table goes into an array of the script", whole[0] == 5 and whole[3] == 8)
		whole = { 9 }
		check("a shorter table writes only its own elements", whole[0] == 9 and whole[1] == 6)
		whole = { 1, 2, 3, 4, 5, 6 }
		check("a longer table writes only the elements of the array", whole[3] == 4)
		-- A whole table into an array of another plugin. The element at index 1 keeps the value above.
		other_ints = { 40 }
	elseif frames == 3 then
		check("an int write through XPLM", number == 3)
		check("a float array write through XPLM", array[1] == 1.5 and array[2] == 2.5)
		check("each write through XPLM calls the handler", writes == 3)
		print("XLUATEST xlua1_dataref_shapes: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
