// The XLua 1 API that init.lua gives to scripts without a version line.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMDataAccess.h"
#include "XPLMUtilities.h"

#include <catch2/catch_amalgamated.hpp>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace {

int count_calls(XPLMCommandRef, XPLMCommandPhase phase, void* refcon)
{
	if (phase == xplm_CommandBegin)
		++*static_cast<int*>(refcon);
	return 1;
}

} // namespace

TEST_CASE("XLua 1 datarefs and commands and timers work from both sides")
{
	xlua_plugin xlua({ "xlua1_api" });

	// Commands of another plugin, which the script replaces and wraps.
	XPLMCommandRef replace = XPLMCreateCommand("xluatest/other/replace", "");
	XPLMCommandRef wrap = XPLMCreateCommand("xluatest/other/wrap", "");
	int replace_calls = 0, wrap_calls = 0;
	XPLMRegisterCommandHandler(replace, count_calls, 0, &replace_calls);
	XPLMRegisterCommandHandler(wrap, count_calls, 0, &wrap_calls);

	xlua.start();
	xlua.run_frames(12);

	CHECK(fake::log_count("XLUATEST xlua1_api: FAIL") == 0);
	CHECK(XPLMGetDataf(XPLMFindDataRef("xluatest/xlua1/number")) == 7);
	float values[4] = {};
	CHECK(XPLMGetDatavf(XPLMFindDataRef("xluatest/xlua1/array"), values, 0, 4) == 4);
	CHECK(values[0] == 1);
	CHECK(values[3] == 4);
	char text[16] = {};
	XPLMDataRef text_ref = XPLMFindDataRef("xluatest/xlua1/text");
	CHECK(XPLMGetDatab(text_ref, text, 0, sizeof(text) - 1) == 5);
	CHECK(strcmp(text, "hello") == 0);

	// A dataref without a handler is read-only for other plugins.
	CHECK(XPLMCanWriteDataRef(XPLMFindDataRef("xluatest/xlua1/number")) == 0);
	XPLMDataRef writable = XPLMFindDataRef("xluatest/xlua1/writable");
	REQUIRE(XPLMCanWriteDataRef(writable));
	XPLMSetDataf(writable, 2.5f);

	REQUIRE(fake::command_once("xluatest/xlua1/command"));
	REQUIRE(fake::command_once("xluatest/other/replace"));
	REQUIRE(fake::command_once("xluatest/other/wrap"));
	// replace_command takes the command for itself. wrap_command lets it go on to the other handlers.
	CHECK(replace_calls == 0);
	CHECK(wrap_calls == 1);

	xlua.run_frames(10);
	check_script_result("xlua1_api", 11);

	XPLMUnregisterCommandHandler(replace, count_calls, 0, &replace_calls);
	XPLMUnregisterCommandHandler(wrap, count_calls, 0, &wrap_calls);
	xlua.finish();
}

namespace {

// The datarefs of another plugin, with the types that XLua 1 reads and writes.
int other_int = 3;
double other_double = 2.5;
int other_ints[4] = { 10, 20, 30, 40 };
std::string other_bytes = "abc";

int get_int(void*) { return other_int; }
void set_int(void*, int v) { other_int = v; }
double get_double(void*) { return other_double; }
void set_double(void*, double v) { other_double = v; }

// As XPLM requires, a null buffer asks for the size.
int get_ints(void*, int* out, int offset, int max)
{
	if (out == nullptr)
		return 4;
	int n = 0;
	for (; n < max && offset + n < 4; ++n)
		out[n] = other_ints[offset + n];
	return n;
}

void set_ints(void*, int* in, int offset, int count)
{
	for (int n = 0; n < count && offset + n < 4; ++n)
		other_ints[offset + n] = in[n];
}

int get_bytes(void*, void* out, int offset, int max)
{
	int const size = static_cast<int>(other_bytes.size());
	if (out == nullptr)
		return size;
	int const n = std::max(0, std::min(max, size - offset));
	memcpy(out, other_bytes.data() + offset, n);
	return n;
}

void set_bytes(void*, void* in, int offset, int count)
{
	other_bytes.resize(offset);
	other_bytes.append(static_cast<char const*>(in), count);
}

std::vector<XPLMDataRef> register_other_datarefs()
{
	return {
	XPLMRegisterDataAccessor("xluatest/other/int", xplmType_Int, 1, get_int, set_int, nullptr, nullptr, nullptr,
							 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr),
	XPLMRegisterDataAccessor("xluatest/other/double", xplmType_Double, 1, nullptr, nullptr, nullptr, nullptr,
							 get_double, set_double, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr),
	XPLMRegisterDataAccessor("xluatest/other/ints", xplmType_IntArray, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
							 nullptr, get_ints, set_ints, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr),
	XPLMRegisterDataAccessor("xluatest/other/bytes", xplmType_Data, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
							 nullptr, nullptr, nullptr, nullptr, nullptr, get_bytes, set_bytes, nullptr, nullptr),
	};
}

} // namespace

TEST_CASE("XLua 1 datarefs of each type work from both sides")
{
	xlua_plugin xlua({ "xlua1_types" });
	std::vector<XPLMDataRef> const other = register_other_datarefs();
	xlua.start();
	xlua.run_frames(2);

	// The script wrote into the datarefs of the other plugin.
	CHECK(other_int == 4);
	CHECK(other_double == 3.5);
	CHECK(other_ints[0] == 10);
	CHECK(other_ints[2] == 33);
	CHECK(other_bytes == "xyz");

	// A number dataref of the script reads as an int, a float and a double.
	XPLMDataRef number = XPLMFindDataRef("xluatest/xlua1types/number");
	REQUIRE(number != nullptr);
	CHECK(XPLMGetDatai(number) == 9);
	CHECK(XPLMGetDataf(number) == 9.5f);
	CHECK(XPLMGetDatad(number) == 9.5);

	// An array dataref of the script reads and writes as ints too, and a string dataref as bytes.
	XPLMDataRef array = XPLMFindDataRef("xluatest/xlua1types/array");
	REQUIRE(XPLMCanWriteDataRef(array));
	int ints[3] = { 1, 2, 3 };
	XPLMSetDatavi(array, ints, 0, 3);
	int read_back[3] = {};
	CHECK(XPLMGetDatavi(array, read_back, 0, 3) == 3);
	CHECK(read_back[2] == 3);
	XPLMDataRef text = XPLMFindDataRef("xluatest/xlua1types/text");
	REQUIRE(XPLMCanWriteDataRef(text));
	XPLMSetDatab(text, const_cast<char*>("set"), 0, 3);

	xlua.run_frames(2);
	check_script_result("xlua1_types", 7);

	// finish() checks the datarefs of XLua only.
	for (XPLMDataRef d : other)
		XPLMUnregisterDataAccessor(d);
	xlua.finish();
}
