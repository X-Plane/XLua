-- An XLua 1 command handler and timer raise an error. The log must show the message of each error, and a
-- traceback of the command handler error.

create_command("xluatest/callback_traceback_v1/command", "fails", function(phase, duration)
	error("the XLua 1 command handler fails on purpose")
end)

function flight_start()
	run_after_time(function() error("the XLua 1 timer fails on purpose") end, 0.05)
end
