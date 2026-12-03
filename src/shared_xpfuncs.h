#ifndef LEGACY_XPFUNCS_HEADER
#define LEGACY_XPFUNCS_HEADER

extern "C" {
	#include <lua.h>
	#include <lauxlib.h>
}

#include <cstring>
#include <string>
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <filesystem>

// This is kind of a mess - Lua [annoyingly] doesn't give you a way to store a closure/Lua interpreter function
// in C space.  The hack is to use luaL_ref to fill a new key in the registry table with a copy of ANY value from
// the stack - since this is type agnostic and takes a strong reference it (1) prevents the closure from being
// garbage collected and (2) works with closures.

// The most callbacks that share one refcon in one API. XPLMCreateAvionics_t has 14. The generated glue asserts that
// its slots fit. Do not take this from generated code: the mobile build compiles this file without the glue.
constexpr int kMaxCallbackSlots = 14;

// The slot of the callback in a record that has only one. Each hand-written record has only one.
constexpr int kSlotOnly = 0;

class notify_cb_t
{
public:
	notify_cb_t() = delete;
	notify_cb_t(lua_State* inL, int s);
	~notify_cb_t();

	int get_capture(void) const { return origRefconRegIndex; }
	// True if the record has no refcon value and no closure.
	bool is_empty(void) const;
	// The main state of the interpreter. Callbacks run on it, never on a coroutine thread: a coroutine can be
	// suspended when the callback comes, or it can end and be collected.
	lua_State* L = nullptr;
	// The thread that made the registration call, which can be a coroutine. Use it only during that call, to read
	// the arguments from its stack. After the call it can point to a collected thread.
	lua_State* caller_L = nullptr;
	// The registry index of the closure in each slot, or LUA_REFNIL. The generator gives each callback a slot: its
	// position among the callbacks that share its refcon. The thunk for a callback knows its slot.
	std::array<int, kMaxCallbackSlots> slots;

	static constexpr int kNeverPersist = 0;

private:
	int origRefconRegIndex = kNeverPersist;
	static int nilRefCount;
};

std::string get_log_prefix(char l='I');
std::filesystem::path get_current_script_path(lua_State* L);
// The XLua major version that the script in L asks for.
int get_xlua_compat_major(lua_State* L);

enum class xlua_log_level { debug, info, warn, error };

// Desktop ignores the level: the E/I letter there comes from whether L has a live stack. On mobile the level is what
// reaches the sim log, and each call becomes exactly one sim log entry.
int log_message(xlua_log_level level, lua_State *L, char const* format, ...);
#if MOBILE
void write_sim_log(xlua_log_level level, std::string text);
#endif

std::shared_ptr<notify_cb_t> wrap_lua_func_no_userref(lua_State* L, int idx, std::string const& cb_typename);
lua_State* setup_lua_callback(notify_cb_t const* cb, int slot);
std::shared_ptr<notify_cb_t> capture_lua_value(lua_State* L, int idx);

// Store the function at func_stack_idx (or nil, if optional) in the given slot. cb_typename is only for error messages.
// Returns true if the slot now has a function.
bool wrap_next_lua_func(std::shared_ptr<notify_cb_t> cb, int func_stack_idx, bool optional, int slot, std::string const& cb_typename);
void xlua_remove_callback(std::shared_ptr<notify_cb_t> cb);

// Raw-pointer overload for callback bodies, which only hold the cast void* refcon
// (notify_cb_t const*), not the owning shared_ptr. Erases the matching entry from the
// registry by identity (heterogeneous O(1) lookup); a no-op if the entry is already gone.
void xlua_remove_callback(notify_cb_t const* cb);

std::optional<std::string> xlua_checkoptstring(lua_State* L, int narg);
std::optional<float>       xlua_checkoptfloat(lua_State* L, int narg);
std::optional<double>      xlua_checkoptdouble(lua_State* L, int narg);
std::optional<int>         xlua_checkoptint(lua_State* L, int narg);

// Syntactic sugar to make the code-generation simpler.
inline bool         xlua_checkboolean(lua_State* L, int narg)   { luaL_checktype(L, narg, LUA_TBOOLEAN); return lua_toboolean(L, narg); }
inline int          xlua_checkinteger(lua_State* L, int narg)   { return static_cast<int>(luaL_checkinteger(L, narg)); }
inline lua_Number   xlua_checknumber (lua_State* L, int narg)   { return luaL_checknumber(L, narg); }
inline char const*  xlua_checkstring (lua_State* L, int narg)   { return luaL_checkstring(L, narg); }
inline uint8_t      xlua_checkbyte   (lua_State* L, int narg)   { return static_cast<uint8_t>(std::clamp(luaL_checkinteger(L, narg), static_cast<lua_Integer>(0), static_cast<lua_Integer>(255))); }

// Lenient counterparts for copying a lua table back into a C array inside a callback body.
// That copy-back runs after the pcall has returned, so a luaL_check* raising on a slot the
// script legitimately left nil would longjmp with no handler straight into LuaJIT's panic.
// These coerce and yield 0 for anything non-coercible, so the C slot always has valid bytes.
inline int          xlua_tointeger   (lua_State* L, int narg)   { return static_cast<int>(lua_tointeger(L, narg)); }
inline lua_Number   xlua_tonumber    (lua_State* L, int narg)   { return lua_tonumber(L, narg); }
inline uint8_t      xlua_tobyte      (lua_State* L, int narg)   { return static_cast<uint8_t>(std::clamp(lua_tointeger(L, narg), static_cast<lua_Integer>(0), static_cast<lua_Integer>(255))); }

inline void         xlua_pushinteger (lua_State* L, lua_Integer v)  { lua_pushinteger(L, v); }
inline void         xlua_pushnumber  (lua_State* L, lua_Number v)   { lua_pushnumber(L, v); }
inline void         xlua_pushbyte    (lua_State* L, lua_Integer v)  { lua_pushinteger(L, std::clamp(v, static_cast<lua_Integer>(0), static_cast<lua_Integer>(255))); }

template <typename T>
T xlua_checkuserdata(lua_State * L, int narg, const char * msg)
{
	T* ret = static_cast<T*>(lua_touserdata(L, narg));
	if (ret == NULL)
	{
		luaL_argerror(L, narg, msg);			// never returns
		return T{};								// Keeps compiler happy
	}
	return *ret;
}

template<typename T>
void xlua_pushuserdata(lua_State * state, T data)
{
	T* ud = static_cast<T*>(lua_newuserdata(state, sizeof(T)));
	memcpy(ud, &data, sizeof(T));
}

void xlua_persist_userref(lua_State* L, std::shared_ptr<notify_cb_t> cb);

// The main state of the interpreter of L. L can be a coroutine thread of that interpreter. Keep this state, not L,
// for anything that runs after the current call returns.
lua_State* xlua_main_state(lua_State* L);

// Mark L as dead. Its callbacks stay registered, so the refcons that XPLM holds stay valid, but no
// callback runs Lua code in L after this. Its timers are removed. Use this for a module that failed to
// start: it cannot run, but its interpreter must stay open until the plugin stops.
void xlua_vm_set_dead(lua_State* L);
bool xlua_vm_is_dead(lua_State* L);

// Release the persisted callbacks of L now. lua_close also does this.
void xlua_callback_cleanup(lua_State* L);
bool xlua_is_callback_valid(notify_cb_t const* probe_cb);
void xlua_callback_shutdown(void);

// Call this once on every fresh lua_State produced by luaL_newstate(), before any other XLua call on it.
//
// It installs a panic handler that logs the unprotected-Lua-error context (the
// error message, the script path) before LuaJIT's default abort fires.
// Without this, an unprotected Lua throw (a luaL_check* called outside any
// pcall, a lua_error from a bad host binding, etc.) hits LuaJIT's default
// panic which exit()s the sim with no diagnostic — silently killing the
// process mid-frame and obscuring which script triggered the fault.
//
// It also makes the XLua state of the interpreter. The state keeps the main state of the interpreter, and
// lua_close destroys it, and with it the persisted callbacks, command handlers and timers of L.
void xlua_init_interp(lua_State* L);

// The old name of xlua_init_interp. Some hosts still call it.
void xlua_install_panic_handler(lua_State* L);

#endif
