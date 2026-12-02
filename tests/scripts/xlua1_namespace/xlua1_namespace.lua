-- XLua 1 global tables: init.lua puts the globals of a script in a namespace, and changes each plain global
-- table into a namespace table. Aircraft keep their state and their functions in global tables, and use
-- raw_table for a global table that must stay a plain Lua table.
--
-- Frame 1: the script checks the tables, and writes
--          XLUATEST xlua1_namespace: DONE pass=<n> fail=<n>

local pass, fail = 0, 0
local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		print("XLUATEST xlua1_namespace: FAIL " .. what)
	end
end

-- A table of state with fields and elements.
state = { mode = 1, levels = { 10, 20, 30 } }
state.mode = 2
state.levels[4] = 40

-- A table of functions, as a module.
sys = {}
function sys.double(x) return x * 2 end
sys.limit = 100

-- A table of datarefs.
drefs = {
	power = create_dataref("xluatest/namespace/power", "number"),
	lights = create_dataref("xluatest/namespace/lights", "array[2]"),
}

-- A plain Lua table.
raw_table("messages")
messages = { "a", "b", "c" }

frames = 0
function after_physics()
	frames = frames + 1
	if frames == 1 then
		check("a field of a global table", state.mode == 2)
		check("an element of a nested global table", state.levels[2] == 20 and state.levels[4] == 40)
		check("a function in a global table", sys.double(sys.limit) == 200)
		drefs.lights[1] = 5
		check("an array dataref in a global table", drefs.lights[1] == 5)

		table.insert(messages, "d")
		check("the length of a raw table", #messages == 4)
		local joined = ""
		for _, m in ipairs(messages) do joined = joined .. m end
		check("ipairs over a raw table", joined == "abcd")
		local count = 0
		for _ in pairs(messages) do count = count + 1 end
		check("pairs over a raw table", count == 4)

		local sum = 0
		for _, v in ipairs(state.levels) do sum = sum + v end
		check("ipairs over a nested global table", sum == 100)
		print("XLUATEST xlua1_namespace: DONE pass=" .. pass .. " fail=" .. fail)
	end
end
