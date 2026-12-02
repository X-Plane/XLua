// XLua 1 dataref shapes that aircraft use: array elements found by name, float datarefs of another plugin,
// whole-table assignment, datarefs that another plugin registers late, and writes through XPLM of each type.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMDataAccess.h"

#include <catch2/catch_amalgamated.hpp>

#include <vector>

namespace {

// A float array or int array of another plugin, as X-Plane has many.
template <typename T, int N>
struct other_array {
	T values[N];

	// As XPLM requires, a null buffer asks for the size.
	static int get(void* refcon, T* out, int offset, int max)
	{
		auto* self = static_cast<other_array*>(refcon);
		if (out == nullptr)
			return N;
		int n = 0;
		for (; n < max && offset + n < N; ++n)
			out[n] = self->values[offset + n];
		return n;
	}

	static void set(void* refcon, T* in, int offset, int count)
	{
		auto* self = static_cast<other_array*>(refcon);
		for (int n = 0; n < count && offset + n < N; ++n)
			self->values[offset + n] = in[n];
	}
};

float other_float = 1.5f;
float late_number = 42;
other_array<float, 4> other_floats = { { 10, 11, 12, 13 } };
other_array<int, 4> other_ints = { { 20, 21, 22, 23 } };
other_array<float, 3> late_floats = { { 5, 6, 7 } };

float get_float(void* refcon) { return *static_cast<float*>(refcon); }
void set_float(void* refcon, float v) { *static_cast<float*>(refcon) = v; }

XPLMDataRef register_float(char const* name, float* value)
{
	return XPLMRegisterDataAccessor(name, xplmType_Float, 1, nullptr, nullptr, get_float, set_float, nullptr, nullptr,
									nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, value, value);
}

template <int N>
XPLMDataRef register_floats(char const* name, other_array<float, N>* a)
{
	using A = other_array<float, N>;
	return XPLMRegisterDataAccessor(name, xplmType_FloatArray, 1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
									nullptr, nullptr, A::get, A::set, nullptr, nullptr, a, a);
}

template <int N>
XPLMDataRef register_ints(char const* name, other_array<int, N>* a)
{
	using A = other_array<int, N>;
	return XPLMRegisterDataAccessor(name, xplmType_IntArray, 1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
									A::get, A::set, nullptr, nullptr, nullptr, nullptr, a, a);
}

} // namespace

TEST_CASE("XLua 1 dataref shapes of aircraft scripts work from both sides")
{
	xlua_plugin xlua({ "xlua1_dataref_shapes" });
	std::vector<XPLMDataRef> other = {
		register_float("xluatest/other/float", &other_float),
		register_floats("xluatest/other/floats", &other_floats),
		register_ints("xluatest/other/ints", &other_ints),
	};

	// Another plugin can register its datarefs after XLua loads the scripts. XLua finds them when the
	// aircraft loads.
	xlua.start_plugin();
	other.push_back(register_float("xluatest/other/late_number", &late_number));
	other.push_back(register_floats("xluatest/other/late_floats", &late_floats));
	xlua.load_aircraft();
	// XLua warns about the dataref that nobody registered.
	CHECK(fake::log_count("xluatest/other/missing is used but not defined") == 1);

	xlua.run_frames(1);

	// The writes of the script into the datarefs of the other plugin.
	CHECK(other_float == 2.5f);
	CHECK(other_floats.values[1] == 111);
	CHECK(other_floats.values[2] == 112);
	CHECK(other_ints.values[0] == 40);
	CHECK(other_ints.values[1] == 221);
	CHECK(late_number == 43);
	CHECK(late_floats.values[1] == 66);

	// The whole-table assignments of the script, read through XPLM.
	float whole[4] = {};
	CHECK(XPLMGetDatavf(XPLMFindDataRef("xluatest/shapes/whole"), whole, 0, 4) == 4);
	CHECK(whole[0] == 1);
	CHECK(whole[3] == 4);

	// Writes into the datarefs of the script, with the types that the script did not use.
	XPLMDataRef number = XPLMFindDataRef("xluatest/shapes/number");
	REQUIRE(XPLMCanWriteDataRef(number));
	XPLMSetDatad(number, 4.25);
	CHECK(XPLMGetDatad(number) == 4.25);
	XPLMSetDatai(number, 3);
	CHECK(XPLMGetDatai(number) == 3);
	float floats[2] = { 1.5f, 2.5f };
	XPLMSetDatavf(XPLMFindDataRef("xluatest/shapes/array"), floats, 1, 2);

	xlua.run_frames(2);
	check_script_result("xlua1_dataref_shapes", 15);

	for (XPLMDataRef d : other)
		XPLMUnregisterDataAccessor(d);
	xlua.finish();
}

TEST_CASE("XLua 1 whole table assignment works for a late array dataref after a read")
{
	other_array<float, 3> unread = { { 1, 2, 3 } };
	xlua_plugin xlua({ "xlua1_late_array" });
	xlua.start_plugin();
	XPLMDataRef late = register_floats("xluatest/other/late_floats", &late_floats);
	XPLMDataRef late_unread = register_floats("xluatest/other/late_unread", &unread);
	xlua.load_aircraft();
	xlua.run_frames(1);
	check_script_result("xlua1_late_array", 3);

	CHECK(late_floats.values[0] == 50);
	CHECK(late_floats.values[1] == 60);
	CHECK(late_floats.values[2] == 7);
	CHECK(unread.values[0] == 70);
	CHECK(unread.values[1] == 2);

	XPLMUnregisterDataAccessor(late);
	XPLMUnregisterDataAccessor(late_unread);
	xlua.finish();
}
