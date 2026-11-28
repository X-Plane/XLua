--[[ XLua 2.0 ]]
-- Callbacks that XPLM calls one time (XPLMLoadObjectAsync) or only before the call returns
-- (XPLMLookupObjects), and records that keep several callbacks for one refcon.
--   xluatest/records/load_async: starts an async object load. The refcon is an object that sets
--   xluatest/records/async_refcon_freed when Lua frees it.
--   xluatest/records/lookup: one object lookup with a refcon of the same kind (lookup_refcon_freed), and then
--   1000 more lookups.
--   xluatest/records/collect: runs the garbage collector.
--   xluatest/records/loaded_calls, enumerator_calls: the calls of the callbacks.
--   xluatest/records/slots: a dataref with a different read and write callback for each type. Each read
--   gives a different value, and each write sets xluatest/records/last_write.
--   At enable, a window with all six callbacks. Each one adds 1 to its own count in xluatest/records/window.

local loaded_calls, enumerator_calls = 0, 0
local async_refcon_freed, lookup_refcon_freed = 0, 0
local last_write = 0
local window_calls = { 0, 0, 0, 0, 0, 0 }

-- An object that calls on_free when the garbage collector frees it.
local function freed_sign(on_free)
	local p = newproxy(true)
	getmetatable(p).__gc = on_free
	return p
end

local function add_int(name, read)
	XPLMRegisterDataAccessor("xluatest/records/" .. name, XPLMDataTypeID.xplmType_Int, false, read,
		nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil)
end

local function add_command(name, handler)
	XPLMRegisterCommandHandler(XPLMCreateCommand("xluatest/records/" .. name, name), function(cmd, phase)
		if phase == XPLMCommandPhase.xplm_CommandBegin then
			handler()
		end
		return true
	end, true, nil)
end

local function on_object_loaded(object, refcon)
	loaded_calls = loaded_calls + 1
end

local function on_object_found(path, refcon)
	enumerator_calls = enumerator_calls + 1
end

function XPluginStart()
	return true
end

function XPluginEnable()
	add_int("loaded_calls", function() return loaded_calls end)
	add_int("enumerator_calls", function() return enumerator_calls end)
	add_int("async_refcon_freed", function() return async_refcon_freed end)
	add_int("lookup_refcon_freed", function() return lookup_refcon_freed end)
	add_int("last_write", function() return last_write end)

	add_command("load_async", function()
		XPLMLoadObjectAsync("lib/object.obj", on_object_loaded, freed_sign(function() async_refcon_freed = 1 end))
	end)
	add_command("lookup", function()
		XPLMLookupObjects("lib/object.obj", 0, 0, on_object_found, freed_sign(function() lookup_refcon_freed = 1 end))
		for i = 1, 1000 do
			XPLMLookupObjects("lib/object.obj", 0, 0, on_object_found, i)
		end
	end)
	add_command("collect", function()
		collectgarbage("collect")
		collectgarbage("collect")
	end)

	local T = XPLMDataTypeID
	XPLMRegisterDataAccessor("xluatest/records/slots",
		T.xplmType_Int + T.xplmType_Float + T.xplmType_Double + T.xplmType_IntArray + T.xplmType_FloatArray + T.xplmType_Data,
		true,
		function() return 1 end, function(refcon, v) last_write = 10 + v end,
		function() return 2.5 end, function(refcon, v) last_write = 20 + v end,
		function() return 3.25 end, function(refcon, v) last_write = 30 + v end,
		function(refcon, values) values[1] = 4 return 1 end, function(refcon, values) last_write = 40 + values[1] end,
		function(refcon, values) values[1] = 5.5 return 1 end, function(refcon, values) last_write = 50 + values[1] end,
		function(refcon, values) values[1] = 6 return 1 end, function(refcon, values) last_write = 60 + values[1] end,
		"read refcon", "write refcon")

	-- The window callbacks in the order of XPLMCreateWindow_t.
	local function count(i)
		return function()
			window_calls[i] = window_calls[i] + 1
			return 1
		end
	end
	XPLMCreateWindowEx({ left = 0, top = 100, right = 100, bottom = 0, visible = true,
		drawWindowFunc = count(1), handleMouseClickFunc = count(2), handleKeyFunc = count(3),
		handleCursorFunc = count(4), handleMouseWheelFunc = count(5), handleRightClickFunc = count(6) })
	XPLMRegisterDataAccessor("xluatest/records/window", T.xplmType_IntArray, false,
		nil, nil, nil, nil, nil, nil,
		function(refcon, values, offset, max)
			for i = 1, 6 do
				values[i] = window_calls[i]
			end
			return 6
		end, nil, nil, nil, nil, nil, nil, nil)
	return true
end
