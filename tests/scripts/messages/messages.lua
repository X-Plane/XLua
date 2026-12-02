--[[ XLua 2.0 ]]
-- Writes one line for each message that the script gets, with the type and the value of the parameter:
--   XLUATEST messages: message <id> from <sender> is <type> <value>

function XPluginStart()
	return true
end

function XPluginEnable()
	return true
end

function XPluginReceiveMessage(from, message, param)
	XPLMDebugString(string.format("XLUATEST messages: message %d from %d is %s %s\n", message, from, type(param), tostring(param)))
end
