// The parameter that a script gets with each plugin message. XPLM gives the parameter as a void pointer, and
// XLua converts it to the Lua type that the documentation of the message gives.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMPlugin.h"

#include <catch2/catch_amalgamated.hpp>

#include <cstdint>
#include <string>

extern "C" void XPluginReceiveMessage(XPLMPluginID from, int message, void* param);

namespace {

// Sends a message from X-Plane and returns the line that the script wrote for it.
std::string send(int message, void* param, XPLMPluginID from = XPLM_PLUGIN_XPLANE)
{
	std::string const prefix = "XLUATEST messages: message " + std::to_string(message) + " from " + std::to_string(from) + " is ";
	size_t const start = fake::log().size();
	XPluginReceiveMessage(from, message, param);
	size_t const p = fake::log().find(prefix, start);
	INFO("log:\n" << fake::log().substr(start));
	REQUIRE(p != std::string::npos);
	size_t const end = fake::log().find('\n', p);
	return fake::log().substr(p + prefix.size(), end - p - prefix.size());
}

void* int_param(intptr_t value) { return reinterpret_cast<void*>(value); }

} // namespace

TEST_CASE("A message whose parameter is an integer gives the script a number")
{
	xlua_plugin xlua({ "messages" });
	xlua.start();

	// The parameter is an int, bit-cast to a pointer. The values do not start the aircraft load of XLua itself.
	CHECK(send(XPLM_MSG_PLANE_LOADED, int_param(2)) == "number 2");
	CHECK(send(XPLM_MSG_LIVERY_LOADED, int_param(1)) == "number 1");
	CHECK(send(XPLM_MSG_PRO_LICENSE_CHANGED, int_param(2)) == "number 2");
	CHECK(send(XPLM_MSG_PLANE_UNLOADED, int_param(3)) == "number 3");

	// XLua does not know the parameter of a message from another plugin, so the script gets nil.
	CHECK(send(0x01000000, int_param(5), 5) == "nil nil");
	xlua.finish();
}
