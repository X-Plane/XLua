--[[ XLua 2.0 ]]
-- Values of each kind that go between Lua and XPLM: handles, plugin IDs, characters, strings, structs and
-- callbacks that are not given. The script checks what it gets, and the test checks what XPLM gets.
--   At enable, it makes two windows with XPLMCreateWindowEx. Only the first has a draw callback and a key
--   callback. The other callbacks and some fields are not given.
--   xluatest/types/value: an int dataref with only a read callback.
--   xluatest/types/lookup: calls XPLMLookupObjects.
--   xluatest/types/map_without_overrides and map_with_overrides: call XPLMMapDisplayScaleMeter with and
--   without the optional struct.
--   xluatest/types/control_camera: gives XPLM a camera callback that changes one field of the position.
--   xluatest/types/done: writes the result line.

local pass, fail = 0, 0

local function check(ok, what)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		XPLMDebugString("XLUATEST types: FAIL " .. what .. "\n")
	end
end

local window, other_window
local draws, keys = 0, 0

local function add_command(name, handler)
	XPLMRegisterCommandHandler(XPLMCreateCommand("xluatest/types/" .. name, name), function(cmd, phase)
		if phase == XPLMCommandPhase.xplm_CommandBegin then
			handler()
		end
		return true
	end, true, nil)
end

local function draw(id, refcon)
	draws = draws + 1
	-- The handle in a callback is equal to the handle that the create call gave, and not to another one.
	check(id == window, "the draw callback gets the window handle")
	check(id ~= other_window, "the draw callback handle is not equal to another window")
	check(refcon == nil, "a refcon that is not given is nil")
end

local function key(id, char, flags, virtual_key, refcon, losing_focus)
	keys = keys + 1
	check(id == window, "the key callback gets the window handle")
	-- A C char is a number in Lua, not a string.
	check(char == 97, "a char goes to Lua as its code")
	check(virtual_key == 65, "a virtual key goes to Lua as its code")
	check(losing_focus == false, "an int that the API calls a boolean goes to Lua as a boolean")
end

function XPluginStart()
	return true
end

function XPluginEnable()
	window = XPLMCreateWindowEx({ left = 10, top = 200, right = 110, bottom = 100, visible = true,
		drawWindowFunc = draw, handleKeyFunc = key })
	other_window = XPLMCreateWindowEx({ left = 0, top = 50, right = 50, bottom = 0 })
	check(window ~= nil and other_window ~= nil, "XPLMCreateWindowEx gives a handle")
	check(window == window and window ~= other_window, "a handle is equal only to itself")

	XPLMRegisterDataAccessor("xluatest/types/value", XPLMDataTypeID.xplmType_Int, false, function() return 5 end,
		nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil)
	-- Two finds of the same dataref give equal handles.
	local a, b = XPLMFindDataRef("xluatest/types/value"), XPLMFindDataRef("xluatest/types/value")
	check(a ~= nil and a == b, "two finds of one dataref give equal handles")
	check(a ~= XPLMFindDataRef("sim/time/total_running_time_sec"), "handles of two datarefs are not equal")

	-- A plugin ID is a plain integer, so it compares with the integer constants.
	local me = XPLMGetMyID()
	check(type(me) == "number" and me == 1, "XPLMGetMyID gives a number")
	check(XPLMFindPluginBySignature("xluatest.none") == XPLM_NO_PLUGIN_ID, "a plugin ID compares with XPLM_NO_PLUGIN_ID")

	-- Strings that XPLM writes into buffers come back as Lua strings.
	local info = XPLMGetPluginInfo(me)
	check(info.outName == "xlua" and info.outSignature == "xlua.test", "XPLMGetPluginInfo gives the strings")

	add_command("lookup", function()
		local paths = {}
		local count = XPLMLookupObjects("lib/object", 0, 0, function(path, refcon)
			check(type(path) == "string", "a char* goes to Lua as a string")
			check(refcon == "my refcon", "the enumerator gets the refcon")
			paths[#paths + 1] = path
		end, "my refcon")
		check(count == 2 and paths[1] == "lookup/a.obj" and paths[2] == "lookup/b.obj", "the enumerator gets each path")
	end)

	-- Only the first call gives the optional struct. The tables do not give all fields.
	add_command("map_without_overrides", function()
		XPLMMapDisplayScaleMeter(nil, { left = 5 }, nil, 1, 2)
	end)
	add_command("map_with_overrides", function()
		XPLMMapDisplayScaleMeter(nil, {}, { datLat = 45 }, 1, 2)
	end)

	add_command("control_camera", function()
		XPLMControlCamera(XPLMCameraControlDuration.xplm_ControlCameraUntilViewChanges, function(position, losing, refcon)
			check(position.x == 1 and position.zoom == 7, "the camera callback gets the position")
			check(losing == false, "the camera callback gets losing control as a boolean")
			position.x = 100
			position.zoom = nil
			return true
		end, nil)
	end)

	add_command("done", function()
		check(draws == 1 and keys == 1, "each window callback ran one time")
		XPLMDebugString(string.format("XLUATEST types: DONE pass=%d fail=%d\n", pass, fail))
	end)
	return true
end

function XPluginDisable()
	XPLMDestroyWindow(window)
	XPLMDestroyWindow(other_window)
end
