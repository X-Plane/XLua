// Each XLua 2 function gives its arguments to XPLM and returns the results of XPLM to the script.
//
// gen_glue_calls.py reads the Lua headers and lists each function with its Lua parameters and results.
// The test calls each function with a different known value for each parameter. The XPLM stubs record
// the values that they get (see stub_recorder.h), and the test finds each value by the name of its C
// parameter. The armed stub returns known values, and the test checks them in the results of the call.

#include "host.h"
#include "stub_recorder.h"

#include "module.h"
#include "shared_xpfuncs.h"

#include <catch2/catch_amalgamated.hpp>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

enum class glue_kind { none, integer, number, string, boolean, handle };

struct glue_param {
	char const*	name;
	glue_kind	kind;
};

struct glue_result {
	int			index;		// 0 for the first value that the function returns.
	char const*	field;		// The field of a table result, or "" for the value itself.
	glue_kind	kind;		// From the type in the Lua header.
	char const*	annotated;	// The type in the Lua header.
};

struct glue_function {
	char const*					name;
	std::vector<glue_param>		params;
	std::vector<glue_result>	results;
	char const*					skip;		// Why the test cannot call the function, or "".
};

std::vector<glue_function> const kFunctions = {
#include "glue_calls.inc"
};

// Parameters that the glue reads as one character. The header declares them as strings.
std::set<std::pair<std::string_view, std::string_view>> const kCharParams = {
	{ "XPLMGetVirtualKeyDescription", "inVirtualKey" },
};

// The known value of parameter i.
std::int64_t integer_arg(int i) { return 100 + i; }
double number_arg(int i) { return i + 0.5; }
std::string string_arg(int i) { return "s" + std::to_string(i); }
void* handle_arg(int i) { return reinterpret_cast<void*>(0x1000 + 16 * i); }

bool is_char_param(char const* function, char const* param) { return kCharParams.contains({ function, param }); }

void push_arg(lua_State* L, char const* function, glue_param const& p, int i)
{
	if (is_char_param(function, p.name))
	{
		lua_pushstring(L, "A");
		return;
	}
	switch (p.kind)
	{
	case glue_kind::integer: lua_pushinteger(L, static_cast<lua_Integer>(integer_arg(i))); break;
	case glue_kind::number: lua_pushnumber(L, number_arg(i)); break;
	case glue_kind::string: lua_pushstring(L, string_arg(i).c_str()); break;
	case glue_kind::boolean: lua_pushboolean(L, 1); break;
	case glue_kind::handle: xlua_pushuserdata<void*>(L, handle_arg(i)); break;
	case glue_kind::none: lua_pushnil(L); break;
	}
}

stub::arg const* find_arg(stub::call const& c, std::string const& name)
{
	for (stub::arg const& a : c.args)
		if (a.name == name)
			return &a;
	return nullptr;
}

// The only parameter of the call whose name starts with "out". Each XPLM function with a single output
// names it so today. If one does not, the check of its result fails.
std::optional<stub::arg> single_output(stub::call const& c)
{
	std::optional<stub::arg> found;
	for (stub::arg const& a : c.args)
	{
		if (a.name.starts_with("out"))
		{
			if (found)
				return std::nullopt;
			found = a;
		}
	}
	return found;
}

// A handle is a full userdata that holds the pointer.
void* handle_at(lua_State* L, int idx)
{
	return lua_type(L, idx) == LUA_TUSERDATA ? *static_cast<void**>(lua_touserdata(L, idx)) : nullptr;
}

// Checks that the Lua parameter i reached XPLM.
void check_param(stub::call const& c, glue_param const& p, int i)
{
	INFO("parameter " << p.name);
	stub::arg const* a = find_arg(c, p.name);
	CHECK(a != nullptr);
	if (a == nullptr)
		return;
	if (is_char_param(c.function.c_str(), p.name))
	{
		CHECK(a->integer == 'A');
		return;
	}
	switch (p.kind)
	{
	case glue_kind::integer: CHECK(a->integer == integer_arg(i)); break;
	case glue_kind::number: CHECK(a->number == Catch::Approx(number_arg(i))); break;
	case glue_kind::string: CHECK(a->text == string_arg(i)); break;
	case glue_kind::boolean: CHECK(a->integer == 1); break;
	case glue_kind::handle: CHECK(a->pointer == handle_arg(i)); break;
	case glue_kind::none: break;
	}
}

// Checks that the Lua value at idx has the type that the Lua header declares for result r.
void check_annotated_type(lua_State* L, int idx, glue_result const& r)
{
	INFO("the header declares " << r.annotated << ", the value is a " << lua_typename(L, lua_type(L, idx)));
	switch (r.kind)
	{
	case glue_kind::integer:
	case glue_kind::number: CHECK(lua_type(L, idx) == LUA_TNUMBER); break;
	case glue_kind::string: CHECK(lua_type(L, idx) == LUA_TSTRING); break;
	case glue_kind::boolean: CHECK(lua_type(L, idx) == LUA_TBOOLEAN); break;
	case glue_kind::handle: CHECK(lua_type(L, idx) == LUA_TUSERDATA); break;
	case glue_kind::none: break;
	}
}

// Checks the Lua value at idx against the known output that the stub wrote into a. kind is the type
// in the Lua header: an integer output can be a boolean for the script.
void check_output(lua_State* L, int idx, stub::arg const& a, glue_kind kind)
{
	switch (a.type)
	{
	case stub::kind::out_integer:
		// A header type that the test does not know (userdata) cannot say if the value is a boolean.
		if (kind == glue_kind::boolean || (kind == glue_kind::none && lua_type(L, idx) == LUA_TBOOLEAN))
		{
			CHECK(lua_type(L, idx) == LUA_TBOOLEAN);
			CHECK(lua_toboolean(L, idx) == 1);
		}
		else
		{
			CHECK(lua_type(L, idx) == LUA_TNUMBER);
			CHECK(lua_tonumber(L, idx) == static_cast<double>(stub::out_integer(a.position)));
		}
		break;
	case stub::kind::out_number:
		CHECK(lua_tonumber(L, idx) == Catch::Approx(stub::out_number(a.position)));
		break;
	case stub::kind::out_pointer:
		CHECK(handle_at(L, idx) == stub::out_pointer(a.position));
		break;
	case stub::kind::out_text:
		CHECK(lua_type(L, idx) == LUA_TSTRING);
		if (lua_type(L, idx) == LUA_TSTRING)
			CHECK(std::string(lua_tostring(L, idx)) == stub::out_text_value);
		break;
	case stub::kind::pointer:
		// A struct output. Other tests check the fields of each struct type.
		CHECK(lua_istable(L, idx));
		break;
	case stub::kind::out_string:
		// The stub writes a known text that fits the buffer. It does not write into a buffer of unknown size,
		// and then the glue returns its empty buffer. A char[1] holds one byte, and the glue gives it back as
		// an integer: here the terminator of the empty text, 0.
		if (a.size == 1)
		{
			CHECK(lua_type(L, idx) == LUA_TNUMBER);
			CHECK(lua_tonumber(L, idx) == 0);
		}
		else
		{
			CHECK(lua_type(L, idx) == LUA_TSTRING);
			if (lua_type(L, idx) == LUA_TSTRING)
				CHECK(std::string(lua_tostring(L, idx)) == stub::out_string_value(a.position, a.size));
		}
		break;
	default:
		FAIL_CHECK("the field names a parameter that is not an output");
	}
}

// Checks the Lua value at idx against the known value that the stub returned. kind is the type in the
// Lua header: an integer return can be a boolean for the script.
void check_return(lua_State* L, int idx, stub::call const& c, glue_kind kind)
{
	switch (c.result)
	{
	case stub::result_kind::integer:
		// A header type that the test does not know (userdata) cannot say if the value is a boolean.
		if (kind == glue_kind::boolean || (kind == glue_kind::none && lua_type(L, idx) == LUA_TBOOLEAN))
		{
			CHECK(lua_type(L, idx) == LUA_TBOOLEAN);
			CHECK(lua_toboolean(L, idx) == 1);
		}
		else
		{
			CHECK(lua_type(L, idx) == LUA_TNUMBER);
			CHECK(lua_tonumber(L, idx) == static_cast<double>(stub::return_integer));
		}
		break;
	case stub::result_kind::number:
		CHECK(lua_tonumber(L, idx) == Catch::Approx(stub::return_number));
		break;
	case stub::result_kind::string:
		CHECK(lua_type(L, idx) == LUA_TSTRING);
		if (lua_type(L, idx) == LUA_TSTRING)
			CHECK(std::string(lua_tostring(L, idx)) == stub::return_string);
		break;
	case stub::result_kind::pointer:
		CHECK(handle_at(L, idx) == stub::return_pointer());
		break;
	case stub::result_kind::none:
		FAIL_CHECK("the Lua header names a result, but the XPLM function returns nothing");
	}
}

} // namespace

TEST_CASE("Each XLua 2 function gives its arguments to XPLM and returns the results of XPLM")
{
	module_host host({ "sweep" });
	lua_State* L = host.load("sweep")->get_interp();
	int const top = lua_gettop(L);

	int called = 0, expected = 0;
	std::vector<std::string> not_recorded;
	for (glue_function const& f : kFunctions)
		expected += (*f.skip == 0);
	for (glue_function const& f : kFunctions)
	{
		if (*f.skip)
			continue;
		INFO("function " << f.name);
		stub::clear();
		stub::arm(f.name);

		lua_getglobal(L, f.name);
		REQUIRE(lua_isfunction(L, -1));
		for (size_t i = 0; i < f.params.size(); ++i)
			push_arg(L, f.name, f.params[i], static_cast<int>(i));
		if (lua_pcall(L, static_cast<int>(f.params.size()), LUA_MULTRET, 0) != 0)
		{
			INFO("error: " << lua_tostring(L, -1));
			CHECK(false);
			lua_settop(L, top);
			continue;
		}

		// Each function that the test calls must reach its XPLM stub.
		std::optional<stub::call> const c = stub::last_call(f.name);
		if (!c)
		{
			not_recorded.push_back(f.name);
			lua_settop(L, top);
			continue;
		}
		++called;

		for (size_t i = 0; i < f.params.size(); ++i)
			check_param(*c, f.params[i], static_cast<int>(i));

		int const results = lua_gettop(L) - top;
		for (glue_result const& r : f.results)
		{
			INFO("result " << r.index << " " << r.field);
			CHECK(r.index < results);
			if (r.index >= results)
				continue;
			int const idx = top + 1 + r.index;
			if (*r.field)
			{
				CHECK(lua_istable(L, idx));
				stub::arg const* a = find_arg(*c, r.field);
				CHECK(a != nullptr);
				if (!lua_istable(L, idx) || a == nullptr)
					continue;
				lua_getfield(L, idx, r.field);
				check_output(L, lua_gettop(L), *a, r.kind);
				check_annotated_type(L, lua_gettop(L), r);
				lua_pop(L, 1);
			}
			else if (c->result != stub::result_kind::none && r.index == 0)
			{
				check_return(L, idx, *c, r.kind);
				check_annotated_type(L, idx, r);
			}
			else
			{
				// The glue gives back a single output as the value itself.
				std::optional<stub::arg> const out = single_output(*c);
				CHECK(out.has_value());
				if (out)
					check_output(L, idx, *out, r.kind);
				check_annotated_type(L, idx, r);
			}
		}
		lua_settop(L, top);
	}
	stub::clear();

	std::string missing;
	for (std::string const& name : not_recorded)
		missing += name + " ";
	INFO("functions that did not reach their XPLM stub: " << missing);
	CHECK(not_recorded.empty());
	CHECK(called == expected);
	host.finish();
}

// A function that returns a boolean must give false when XPLM returns zero. So a glue that gives back true
// for any value fails.
TEST_CASE("Each XLua 2 function with a boolean result gives false for zero")
{
	module_host host({ "sweep" });
	lua_State* L = host.load("sweep")->get_interp();
	int const top = lua_gettop(L);

	int checked = 0;
	for (glue_function const& f : kFunctions)
	{
		if (*f.skip || f.results.empty() || *f.results[0].field ||
			f.results[0].kind != glue_kind::boolean)
			continue;
		INFO("function " << f.name);
		stub::clear();
		lua_getglobal(L, f.name);
		for (size_t i = 0; i < f.params.size(); ++i)
			push_arg(L, f.name, f.params[i], static_cast<int>(i));
		if (lua_pcall(L, static_cast<int>(f.params.size()), 1, 0) != 0)
		{
			INFO("error: " << lua_tostring(L, -1));
			CHECK(false);
		}
		else
		{
			CHECK(lua_type(L, -1) == LUA_TBOOLEAN);
			CHECK(lua_toboolean(L, -1) == 0);
			++checked;
		}
		lua_settop(L, top);
	}
	stub::clear();
	CHECK(checked > 0);
	host.finish();
}


// XPLMGetNavAidInfo writes one byte into outReg: 1 if the navaid is in the local area, else 0. It is not a
// string. The script must get that value.
TEST_CASE("XPLMGetNavAidInfo gives the outReg byte to the script")
{
	module_host host({ "sweep" });
	lua_State* L = host.load("sweep")->get_interp();
	int const top = lua_gettop(L);
	stub::clear();
	stub::arm("XPLMGetNavAidInfo");
	stub::on_out_string("XPLMGetNavAidInfo", "outReg", [](char* outReg) { outReg[0] = 1; });

	lua_getglobal(L, "XPLMGetNavAidInfo");
	lua_pushinteger(L, 5);
	REQUIRE(lua_pcall(L, 1, 1, 0) == 0);
	REQUIRE(lua_istable(L, -1));
	lua_getfield(L, -1, "outReg");
	INFO("outReg is a " << lua_typename(L, lua_type(L, -1)));
	CHECK(lua_type(L, -1) == LUA_TNUMBER);
	CHECK(lua_tonumber(L, -1) == 1);
	lua_settop(L, top);
	stub::clear();
	host.finish();
}
