--[[ XLua 2.0 ]]
-- A command handler, a timer and the draw callback of an imgui window raise an error. The log must show
-- the message and a traceback of each error.

local window

function XPluginStart()
	XPLMRegisterCommandHandler(XPLMCreateCommand("xluatest/callback_traceback/command", "fails"),
		function() error("the command handler fails on purpose") end, true, nil)
	XLuaRunTimer(XLuaCreateTimer(function() error("the timer fails on purpose") end), 0.05, -1)
	return true
end

function XPluginEnable()
	window = XLuaCreateImguiWindow({ left = 100, top = 400, right = 300, bottom = 200,
		drawWindowFunc = function() error("the window draw fails on purpose") end })
	return true
end

function XPluginDisable()
	XLuaDestroyImguiWindow(window)
end
