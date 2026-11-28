// Values of each kind that go between Lua and XPLM. The script tests/scripts/types checks what Lua gets,
// and these tests check what XPLM gets.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMCamera.h"

#include <catch2/catch_amalgamated.hpp>

#include <string_view>

namespace {

fake::dataref const* find_dataref(std::string_view name)
{
	for (fake::dataref const* d : fake::datarefs())
		if (d->name == name)
			return d;
	FAIL("no dataref " << name);
	return nullptr;
}

} // namespace

TEST_CASE("Handles and IDs and characters and strings and structs go between Lua and XPLM")
{
	xlua_plugin xlua({ "types" });
	xlua.start();

	// The first window gives some fields and two callbacks. XPLM gets zero for each field and a null pointer for
	// each callback that the table does not give, and the size of the struct.
	REQUIRE(fake::windows().size() == 2);
	fake::window* w = fake::windows()[0];
	XPLMCreateWindow_t const& p = w->params;
	CHECK(p.structSize == sizeof(XPLMCreateWindow_t));
	CHECK(p.left == 10);
	CHECK(p.top == 200);
	CHECK(p.visible == 1);
	CHECK(p.decorateAsFloatingWindow == 0);
	CHECK(p.layer == 0);
	CHECK(p.drawWindowFunc != nullptr);
	CHECK(p.handleKeyFunc != nullptr);
	CHECK(p.handleMouseClickFunc == nullptr);
	CHECK(p.handleCursorFunc == nullptr);
	CHECK(p.handleMouseWheelFunc == nullptr);
	CHECK(p.handleRightClickFunc == nullptr);
	CHECK(fake::windows()[1]->params.drawWindowFunc == nullptr);

	// A dataref callback that is nil is a null pointer, so XPLM knows that the dataref has no such accessor.
	fake::dataref const* value = find_dataref("xluatest/types/value");
	CHECK(value->geti != nullptr);
	CHECK(value->seti == nullptr);
	CHECK(value->getf == nullptr);
	CHECK(value->getvi == nullptr);
	CHECK(value->getb == nullptr);
	CHECK(get_int("xluatest/types/value") == 5);

	// The script checks the values that its callbacks get.
	fake::draw_windows();
	p.handleKeyFunc(w, 'a', 0, 'A', p.refcon, 0);
	REQUIRE(fake::command_once("xluatest/types/lookup"));

	// An optional struct that is nil is a null pointer. A table gives only some fields: the others are zero,
	// and the size of the struct is set.
	REQUIRE(fake::command_once("xluatest/types/map_without_overrides"));
	CHECK(fake::map_scale().calls == 1);
	CHECK_FALSE(fake::map_scale().has_overrides);
	CHECK(fake::map_scale().info.structSize == sizeof(XPLMMapDrawInfo_t));
	CHECK(fake::map_scale().info.left == 5);
	CHECK(fake::map_scale().info.right == 0);
	REQUIRE(fake::command_once("xluatest/types/map_with_overrides"));
	CHECK(fake::map_scale().calls == 2);
	REQUIRE(fake::map_scale().has_overrides);
	CHECK(fake::map_scale().overrides.structSize == sizeof(XPLMMapCustomData_t));
	CHECK(fake::map_scale().overrides.datLat == 45);
	CHECK(fake::map_scale().overrides.datLon == 0);

	// A struct that the callback changes goes back to XPLM. A field that the script removes is zero.
	REQUIRE(fake::command_once("xluatest/types/control_camera"));
	fake::callback const camera = fake::last_callback("XPLMControlCamera");
	REQUIRE(camera.func != nullptr);
	XPLMCameraPosition_t position = { 1, 2, 3, 4, 5, 6, 7 };
	CHECK(reinterpret_cast<XPLMCameraControl_f>(camera.func)(&position, 0, camera.refcon) == 1);
	CHECK(position.x == 100);
	CHECK(position.y == 2);
	CHECK(position.roll == 6);
	CHECK(position.zoom == 0);

	REQUIRE(fake::command_once("xluatest/types/done"));
	check_script_result("types", 22);
	xlua.finish();
}
