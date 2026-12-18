-- An XLua 1 script that asks XLua to reload all scripts when the user starts a new flight.
XLuaReloadOnFlightChange()

flight_starts = create_dataref("xluatest/reload/flight_start", "number")
function flight_start() flight_starts = flight_starts + 1 end
