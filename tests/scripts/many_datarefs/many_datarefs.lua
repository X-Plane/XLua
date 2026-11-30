--[[ XLua 2.0 ]]
-- Registers 2000 datarefs xluatest/many/1 to xluatest/many/2000. Each one reads its own number.

function XPluginStart()
	return true
end

function XPluginEnable()
	for i = 1, 2000 do
		XPLMRegisterDataAccessor("xluatest/many/" .. i, XPLMDataTypeID.xplmType_Int, false, function() return i end,
			nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil, nil)
	end
	return true
end
