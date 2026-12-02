--[[ XLua 2.0 ]]
-- A one-shot timer fires after 0.5 seconds. Before it fires, the time left must be above 0. After it fires,
-- the script keeps its handle and asks for the time left again, which must be -1.

local timer
local frame = 0
local pass, fail = 0, 0

local function check(what, ok)
	if ok then
		pass = pass + 1
	else
		fail = fail + 1
		XPLMDebugString("XLUATEST timer_remaining: FAIL " .. what .. "\n")
	end
end

function XPluginStart()
	timer = XLuaCreateTimer(function() end)
	XLuaRunTimer(timer, 0.5, -1)
	XPLMScheduleFlightLoop(XPLMCreateFlightLoop({
		phase = XPLMFlightLoopPhaseType.xplm_FlightLoop_Phase_AfterFlightModel,
		refcon = nil,
		callbackFunc = function()
			frame = frame + 1
			if frame == 2 then
				local remaining = XLuaGetTimerRemaining(timer)
				check("before it fires the time left is " .. tostring(remaining), remaining > 0 and remaining <= 0.5)
			elseif frame == 20 then
				local remaining = XLuaGetTimerRemaining(timer)
				check("after it fired the time left is " .. tostring(remaining), remaining == -1)
				XPLMDebugString("XLUATEST timer_remaining: DONE pass=" .. pass .. " fail=" .. fail .. "\n")
				return 0
			end
			return -1
		end }), -1, true)
	return true
end
