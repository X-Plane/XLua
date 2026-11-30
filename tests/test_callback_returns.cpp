// The value that XPLM gets from a callback whose Lua function returns a correct value, nil, a value of the
// wrong type, or raises an error. XPLM must always get a safe value, the Lua stack must stay as it was, and
// the log must tell the script author what is wrong.

#include "host.h"
#include "fake_xplm.h"

#include "module.h"

#include "XPLMCamera.h"

#include <catch2/catch_amalgamated.hpp>

#include <string>
#include <string_view>

namespace {

char const* const kWarning = "warn: lua callback";
char const* const kError = "this callback fails on purpose";

// The part of the log that the next step writes.
class log_since {
public:
	log_since() : m_start(fake::log().size()) {}
	size_t count(std::string_view text) const
	{
		std::string_view const part = std::string_view(fake::log()).substr(m_start);
		size_t n = 0;
		for (size_t p = part.find(text); p != std::string_view::npos; p = part.find(text, p + text.size()))
			++n;
		return n;
	}

private:
	size_t m_start;
};

// What a step must write to the log: the number of warnings, the text of the warning, and the number of
// error reports.
struct expected_log {
	size_t		warnings = 0;
	char const*	warning_text = "";
	size_t		errors = 0;
};

void check_log(log_since const& step, expected_log const& e)
{
	INFO("log:\n" << fake::log());
	CHECK(step.count(kWarning) == e.warnings);
	if (e.warnings > 0)
		CHECK(step.count(e.warning_text) == e.warnings);
	CHECK(step.count(kError) == e.errors);
}

// The log for each mode of a callback that must return a number.
expected_log number_log(std::string const& mode)
{
	if (mode == "nil")
		return { 1, "returned nil" };
	if (mode == "wrong_type")
		return { 1, "returned table" };
	if (mode == "error")
		return { 0, "", 1 };
	return {};
}

XPLMDataRef find(std::string const& name)
{
	XPLMDataRef ref = XPLMFindDataRef(("xluatest/returns/" + name).c_str());
	INFO("dataref " << name);
	REQUIRE(ref != nullptr);
	return ref;
}

char const* const kModes[] = { "correct", "nil", "wrong_type", "error" };

} // namespace

TEST_CASE("A read callback that does not return a number gives zero and a warning")
{
	module_host host({ "callback_returns" });
	lua_State* L = host.load("callback_returns")->get_interp();
	int const top = lua_gettop(L);

	for (std::string mode : kModes)
	{
		INFO("mode " << mode);
		bool const correct = (mode == "correct");
		{
			log_since step;
			CHECK(XPLMGetDatai(find("int_" + mode)) == (correct ? 42 : 0));
			check_log(step, number_log(mode));
		}
		{
			log_since step;
			CHECK(XPLMGetDataf(find("float_" + mode)) == (correct ? 1.5f : 0.0f));
			check_log(step, number_log(mode));
		}
		{
			log_since step;
			CHECK(XPLMGetDatad(find("double_" + mode)) == (correct ? 2.25 : 0.0));
			check_log(step, number_log(mode));
		}
		{
			// The count that an array read returns. The values are copied back in each mode.
			log_since step;
			int values[5] = {};
			CHECK(XPLMGetDatavi(find("array_" + mode), values, 0, 5) == (correct ? 3 : 0));
			check_log(step, number_log(mode));
		}
		CHECK(lua_gettop(L) == top);
	}
	host.finish();
}

TEST_CASE("The return value of a write callback is ignored and an error in it is reported")
{
	module_host host({ "callback_returns" });
	lua_State* L = host.load("callback_returns")->get_interp();
	int const top = lua_gettop(L);

	for (std::string mode : kModes)
	{
		INFO("mode " << mode);
		log_since step;
		XPLMSetDatai(find("set_" + mode), 7);
		check_log(step, { 0, "", mode == "error" ? 1u : 0u });
		CHECK(lua_gettop(L) == top);
	}
	host.finish();
}

TEST_CASE("A generated callback that returns a boolean uses the Lua truth rules")
{
	module_host host({ "callback_returns" });
	lua_State* L = host.load("callback_returns")->get_interp();
	int const top = lua_gettop(L);

	// As in Lua, only nil and false are false. An error gives false. None of these values is a warning.
	struct row { char const* mode; int result; };
	for (row r : { row{ "correct", 1 }, row{ "false", 0 }, row{ "nil", 0 }, row{ "wrong_type", 1 }, row{ "error", 0 } })
	{
		INFO("mode " << r.mode);
		REQUIRE(fake::command_once((std::string("xluatest/returns/control_camera_") + r.mode).c_str()));
		fake::callback const cb = fake::last_callback("XPLMControlCamera");
		REQUIRE(cb.func != nullptr);

		log_since step;
		XPLMCameraPosition_t position = {};
		CHECK(reinterpret_cast<XPLMCameraControl_f>(cb.func)(&position, 0, cb.refcon) == r.result);
		check_log(step, { 0, "", std::string_view(r.mode) == "error" ? 1u : 0u });
		CHECK(lua_gettop(L) == top);
	}
	host.finish();
}

TEST_CASE("A browser function gives a string in each case and null after an error")
{
	module_host host({ "callback_returns" });
	lua_State* L = host.load("callback_returns")->get_interp();
	int const top = lua_gettop(L);

	// A string goes to X-Plane only through XPLMReturnString, one time for each call. A return that is not a
	// string gives an empty string and a warning. An error gives the JSON value null.
	struct row { char const* mode; char const* result; expected_log log; };
	for (row const& r : { row{ "correct", "reply to {}", {} },
						  row{ "nil", "", { 1, "returned nil; expected string" } },
						  row{ "wrong_type", "", { 1, "returned table; expected string" } },
						  row{ "error", "null", { 0, "", 1 } } })
	{
		INFO("mode " << r.mode);
		REQUIRE(fake::command_once((std::string("xluatest/returns/add_browser_") + r.mode).c_str()));
		fake::callback const cb = fake::last_callback("XPLMWindowAddBrowserFunction");
		REQUIRE(cb.func != nullptr);

		log_since step;
		size_t const return_calls = fake::return_string_calls();
		char const* reply = reinterpret_cast<XPLMBrowserCallback_f>(cb.func)(nullptr, "{}", cb.refcon);
		REQUIRE(reply != nullptr);
		CHECK(std::string(reply) == r.result);
		CHECK(fake::return_string_calls() == return_calls + 1);
		check_log(step, r.log);
		CHECK(lua_gettop(L) == top);
	}
	host.finish();
}
