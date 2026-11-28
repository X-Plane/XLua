// The record that keeps the Lua callbacks and the refcon of one XPLM registration. A record for a callback
// that XPLM calls only one time, or only before the call returns, must be released after that. A record with
// several callbacks must call the correct one.

#include "host.h"
#include "fake_xplm.h"

#include <catch2/catch_amalgamated.hpp>

#include <array>

TEST_CASE("The record of a callback that XPLM calls one time is released after the call")
{
	xlua_plugin xlua({ "callback_records" });
	xlua.start();
	REQUIRE(fake::command_once("xluatest/records/load_async"));
	fake::callback const cb = fake::last_callback("XPLMLoadObjectAsync");
	REQUIRE(cb.func != nullptr);
	auto const loaded = reinterpret_cast<XPLMObjectLoaded_f>(cb.func);

	// Until XPLM calls it, the record keeps the refcon.
	REQUIRE(fake::command_once("xluatest/records/collect"));
	CHECK(get_int("xluatest/records/async_refcon_freed") == 0);

	loaded(fake::object("lib/object.obj"), cb.refcon);
	CHECK(get_int("xluatest/records/loaded_calls") == 1);
	REQUIRE(fake::command_once("xluatest/records/collect"));
	CHECK(get_int("xluatest/records/async_refcon_freed") == 1);

	// A second call is an XPLM defect. It must not run Lua code or crash.
	xlua.allow_log("This is a plugin bug");
	loaded(fake::object("lib/object.obj"), cb.refcon);
	CHECK(get_int("xluatest/records/loaded_calls") == 1);
	xlua.finish();
}

TEST_CASE("The record of a callback that XPLM calls before the call returns is released at the return")
{
	xlua_plugin xlua({ "callback_records" });
	xlua.start();
	REQUIRE(fake::command_once("xluatest/records/lookup"));
	CHECK(get_int("xluatest/records/enumerator_calls") == 1001 * static_cast<int>(std::size(fake::lookup_paths)));

	// The records of the 1001 lookups are released, so XLua does not write the line for 1000 records.
	CHECK(fake::log_count("callbacks are now persisted") == 0);
	REQUIRE(fake::command_once("xluatest/records/collect"));
	CHECK(get_int("xluatest/records/lookup_refcon_freed") == 1);

	// A call after the return is an XPLM defect. It must not run Lua code or crash.
	xlua.allow_log("This is a plugin bug");
	fake::callback const cb = fake::last_callback("XPLMLookupObjects");
	reinterpret_cast<XPLMLibraryEnumerator_f>(cb.func)("late.obj", cb.refcon);
	CHECK(get_int("xluatest/records/enumerator_calls") == 1001 * static_cast<int>(std::size(fake::lookup_paths)));
	xlua.finish();
}

TEST_CASE("A record with several callbacks calls the callback that XPLM asks for")
{
	xlua_plugin xlua({ "callback_records" });
	xlua.start();

	// One dataref with a read and a write callback for each type.
	XPLMDataRef ref = XPLMFindDataRef("xluatest/records/slots");
	REQUIRE(ref != nullptr);
	CHECK(XPLMGetDatai(ref) == 1);
	CHECK(XPLMGetDataf(ref) == 2.5f);
	CHECK(XPLMGetDatad(ref) == 3.25);
	int i = 0;
	float f = 0;
	char b = 0;
	CHECK(XPLMGetDatavi(ref, &i, 0, 1) == 1);
	CHECK(i == 4);
	CHECK(XPLMGetDatavf(ref, &f, 0, 1) == 1);
	CHECK(f == 5.5f);
	CHECK(XPLMGetDatab(ref, &b, 0, 1) == 1);
	CHECK(b == 6);

	XPLMSetDatai(ref, 1);
	CHECK(get_int("xluatest/records/last_write") == 11);
	XPLMSetDataf(ref, 2);
	CHECK(get_int("xluatest/records/last_write") == 22);
	XPLMSetDatad(ref, 3);
	CHECK(get_int("xluatest/records/last_write") == 33);
	i = 4;
	XPLMSetDatavi(ref, &i, 0, 1);
	CHECK(get_int("xluatest/records/last_write") == 44);
	f = 5;
	XPLMSetDatavf(ref, &f, 0, 1);
	CHECK(get_int("xluatest/records/last_write") == 55);
	b = 6;
	XPLMSetDatab(ref, &b, 0, 1);
	CHECK(get_int("xluatest/records/last_write") == 66);

	// One window with six callbacks. Each call adds 1 to the count of that callback only.
	REQUIRE(fake::windows().size() == 1);
	fake::window* w = fake::windows().front();
	XPLMCreateWindow_t const& p = w->params;
	p.drawWindowFunc(w, p.refcon);
	p.handleMouseClickFunc(w, 1, 1, xplm_MouseDown, p.refcon);
	p.handleMouseClickFunc(w, 1, 1, xplm_MouseUp, p.refcon);
	p.handleKeyFunc(w, 'a', 0, 'A', p.refcon, 0);
	p.handleKeyFunc(w, 'b', 0, 'B', p.refcon, 0);
	p.handleKeyFunc(w, 'c', 0, 'C', p.refcon, 0);
	p.handleCursorFunc(w, 1, 1, p.refcon);
	p.handleCursorFunc(w, 1, 1, p.refcon);
	p.handleCursorFunc(w, 1, 1, p.refcon);
	p.handleCursorFunc(w, 1, 1, p.refcon);
	for (int n = 0; n < 5; ++n)
		p.handleMouseWheelFunc(w, 1, 1, 0, 1, p.refcon);
	for (int n = 0; n < 6; ++n)
		p.handleRightClickFunc(w, 1, 1, xplm_MouseDown, p.refcon);

	std::array<int, 6> calls = {};
	REQUIRE(XPLMGetDatavi(XPLMFindDataRef("xluatest/records/window"), calls.data(), 0, 6) == 6);
	CHECK(calls == std::array<int, 6>{ 1, 2, 3, 4, 5, 6 });
	xlua.finish();
}

TEST_CASE("A script can register 2000 datarefs")
{
	xlua_plugin xlua({ "many_datarefs" });
	xlua.start();
	CHECK(get_int("xluatest/many/1") == 1);
	CHECK(get_int("xluatest/many/2000") == 2000);

	// There is no limit. XLua writes one line at each 1000 records, to help find a script that leaks them.
	CHECK(fake::log_count("callbacks are now persisted") == 2);
	CHECK(fake::log_count("ERROR") == 0);
	xlua.finish();
}
