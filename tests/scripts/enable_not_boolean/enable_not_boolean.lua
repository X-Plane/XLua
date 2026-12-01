--[[ XLua 2.0 ]]
-- XPluginEnable returns a number, not a boolean. XLua writes an error and does not run the script.

function XPluginStart()
	return true
end

function XPluginEnable()
	return 1
end
