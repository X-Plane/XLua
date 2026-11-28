--[[ XLua 2.0 ]]
-- Callbacks that return a correct value, nil, a value of the wrong type, or raise an error. The test calls
-- each callback as XPLM would, and checks the value that XPLM gets and the log.
--   xluatest/returns/<type>_<mode>: a dataref whose read callback does <mode>. <type> is int, float,
--   double or array. <mode> is correct, nil, wrong_type or error.
--   xluatest/returns/set_<mode>: a writable int dataref whose write callback does <mode>.
--   xluatest/returns/control_camera_<mode> and xluatest/returns/add_browser_<mode>: commands that give
--   XPLM a camera control callback or a browser function that does <mode>.

local modes = { "correct", "nil", "wrong_type", "error" }

-- The camera callback also has a mode "false".
local camera_modes = { "correct", "false", "nil", "wrong_type", "error" }

local function result(mode, correct)
	if mode == "correct" then
		return correct
	elseif mode == "false" then
		return false
	elseif mode == "nil" then
		return nil
	elseif mode == "wrong_type" then
		return {}
	end
	error("this callback fails on purpose")
end

local function add_dataref(name, type_id, writable, geti, seti, getf, getd, getvi)
	XPLMRegisterDataAccessor("xluatest/returns/" .. name, type_id, writable,
		geti, seti, getf, nil, getd, nil, getvi, nil, nil, nil, nil, nil, nil, nil)
end

local function add_command(name, handler)
	XPLMRegisterCommandHandler(XPLMCreateCommand("xluatest/returns/" .. name, name), handler, true, nil)
end

function XPluginStart()
	return true
end

function XPluginEnable()
	local T = XPLMDataTypeID
	for _, mode in ipairs(modes) do
		add_dataref("int_" .. mode, T.xplmType_Int, false, function() return result(mode, 42) end)
		add_dataref("float_" .. mode, T.xplmType_Float, false, nil, nil, function() return result(mode, 1.5) end)
		add_dataref("double_" .. mode, T.xplmType_Double, false, nil, nil, nil, function() return result(mode, 2.25) end)
		add_dataref("array_" .. mode, T.xplmType_IntArray, false, nil, nil, nil, nil,
			function(refcon, values, offset, max)
				for i = 1, 3 do
					values[i] = 10 * i
				end
				return result(mode, 3)
			end)
		add_dataref("set_" .. mode, T.xplmType_Int, true, function() return 0 end,
			function(refcon, value) return result(mode, value) end)
		add_command("add_browser_" .. mode, function(cmd, phase)
			if phase == XPLMCommandPhase.xplm_CommandBegin then
				XPLMWindowAddBrowserFunction(nil, "reply", function(window, json, refcon)
					return result(refcon, "reply to " .. json)
				end, mode)
			end
			return true
		end)
	end

	for _, mode in ipairs(camera_modes) do
		add_command("control_camera_" .. mode, function(cmd, phase)
			if phase == XPLMCommandPhase.xplm_CommandBegin then
				XPLMControlCamera(XPLMCameraControlDuration.xplm_ControlCameraUntilViewChanges,
					function(position, losing_control, refcon) return result(refcon, true) end, mode)
			end
			return true
		end)
	end
	return true
end
