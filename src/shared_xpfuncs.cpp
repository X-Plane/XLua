#include "shared_xpfuncs.h"

#include "xptimers.h"
#include "xlua_command_bindings.h"

#include "XPLMUtilities.h"
#if MOBILE
	#include "UTL_Debug_Log.h"
#endif

#include <memory>
#include <cassert>
#include <unordered_set>

int notify_cb_t::nilRefCount = -100;

// The address of every notify_cb_t that exists. This set does not own the records. A refcon from XPLM is a bare
// void*, and this set lets us check it without a read of the record. It is never destroyed, because a record
// can be destroyed after the static destructors run.
static std::unordered_set<notify_cb_t const*>& s_live_callbacks = *new std::unordered_set<notify_cb_t const*>;

notify_cb_t::notify_cb_t(lua_State* inL, int s) : L(xlua_main_state(inL)), caller_L(inL), origRefconRegIndex(s)
{
	s_live_callbacks.insert(this);
	slots.fill(LUA_REFNIL);

	// This will normally be a return from a luaL_ref call, always 0 or higher. However, if the refcon is nil then
	// luaL_ref returns LUA_REFNIL. We can't have all these mapping onto each other.
	if (origRefconRegIndex == LUA_REFNIL)
	{
		origRefconRegIndex = --nilRefCount;
	}
	else if (origRefconRegIndex != kNeverPersist && origRefconRegIndex < 0)
	{
		// If we've been created with any negative value except for LUA_REFNIL, or kNeverPersist, this is an XLua bug.
		assert(false);

		origRefconRegIndex = kNeverPersist;
	}
}

notify_cb_t::~notify_cb_t()
{
	s_live_callbacks.erase(this);

	if (L != nullptr)
	{
		if (origRefconRegIndex > 0)
		{
			luaL_unref(L, LUA_REGISTRYINDEX, origRefconRegIndex);
		}

		// Un-pin all functions.
		for (int regidx : slots)
		{
			if (regidx > 0)
			{
				luaL_unref(L, LUA_REGISTRYINDEX, regidx);
			}
		}
	}
}

bool notify_cb_t::is_empty(void) const
{
	// A nil refcon is a negative sentinel, and kNeverPersist is 0. Neither holds a value.
	if (origRefconRegIndex > 0)
		return false;
	return std::all_of(slots.begin(), slots.end(), [](int regidx) { return regidx == LUA_REFNIL; });
}

// Similar idea to above, but capture a value and just return the index into the registry.
std::shared_ptr<notify_cb_t> capture_lua_value(lua_State* L, int idx)
{
	lua_pushvalue(L, idx);
	return std::make_shared<notify_cb_t>(L, luaL_ref(L, LUA_REGISTRYINDEX));
}

#if MOBILE
static xplane_log_priority to_sim_log_priority(xlua_log_level level)
{
	switch (level)
	{
		case xlua_log_level::debug:	return xplane_log_debug;
		case xlua_log_level::info:	return xplane_log_info;
		case xlua_log_level::warn:	return xplane_log_warn;
		case xlua_log_level::error:	return xplane_log_error;
	}
	return xplane_log_error;
}

void write_sim_log(xlua_log_level level, std::string text)
{
	while (!text.empty() && text.back() == '\n')
		text.pop_back();
	xplane_log_write(to_sim_log_priority(level), "LUA", "%s", text.c_str());
}
#endif

int log_message([[maybe_unused]] xlua_log_level level, lua_State *L, char const* const format, ...)
{
	char buffer[2048];
#if MOBILE
	std::string entry;
#else
	char lp = 'I';
	std::string prefix(get_log_prefix());
#endif

	if (L != nullptr)
	{
		lua_Debug ar = {};
		char const* line_prefix = "";

		for (int stack_level = 0; lua_getstack(L, stack_level, &ar); ++stack_level)
		{
#if !MOBILE
			if (lp == 'I')
			{
				lp = 'E';
				prefix = get_log_prefix(lp);
			}
#endif

			lua_getinfo(L, "nSl", &ar);

			char const* source_name = (ar.short_src[0] == 0 ? "memory" : ar.short_src);
			if (ar.source != nullptr && ar.source[0] == '=')
			{
				source_name = &ar.source[1];
			}

			if (ar.name == nullptr)
			{
				snprintf(buffer, sizeof(buffer), "%sOn line %d of '%s':\n", line_prefix, ar.currentline, source_name);
			}
			else
			{
				snprintf(buffer, sizeof(buffer), "%sIn %s on line %d of '%s':\n", line_prefix, ar.name, ar.currentline, source_name);
			}

#if MOBILE
			entry += buffer;
#else
			XPLMDebugString(prefix.c_str()); XPLMDebugString(buffer);
			printf("%s", prefix.c_str()); printf("%s", buffer);
#endif
			buffer[0] = 0;

			line_prefix = " -> ";
			memset(&ar, 0, sizeof(ar));
		}
	}

	va_list args;
	va_start(args, format);
	int result = vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);

#if MOBILE
	write_sim_log(level, entry + buffer);
#else
	std::string output(prefix);
	output += buffer;

	XPLMDebugString(output.c_str());
	printf("%s", output.c_str());
#endif

	return result;
}

bool wrap_next_lua_func(std::shared_ptr<notify_cb_t> cb_record, int func_stack_idx, bool optional, int slot, std::string const& cb_typename)
{
	assert(slot >= 0 && slot < kMaxCallbackSlots);

	if (!lua_isfunction(cb_record->caller_L, func_stack_idx) && !lua_isnil(cb_record->caller_L, func_stack_idx))
	{
		std::string extra_msg = cb_typename + " callback must be a function or nil";
		luaL_argerror(cb_record->caller_L, func_stack_idx, extra_msg.c_str());
		return false;
	}

	if (!optional && lua_isnil(cb_record->caller_L, func_stack_idx))
	{
		std::string extra_msg = cb_typename + " callback must be a function";
		luaL_argerror(cb_record->caller_L, func_stack_idx, extra_msg.c_str());
		return false;
	}

	// Now store the registry reference index into the callback array, in the given position.
	assert(cb_record->slots[slot] == LUA_REFNIL);
	lua_pushvalue(cb_record->caller_L, func_stack_idx);
	cb_record->slots[slot] = luaL_ref(cb_record->caller_L, LUA_REGISTRYINDEX);

	return (cb_record->slots[slot] != LUA_REFNIL);
}

// Given a void * that is really a CB struct, this routine either
// pushes the lua function onto the stack (so that we can then push
// args and pcall) or returns 0 if we should not call because the CB is
// nil or borked.
lua_State* setup_lua_callback(notify_cb_t const* cb, int slot)
{
	if (!cb)
		return nullptr;

	// The liveness check hashes the pointer without a read of the pointee, so it is safe on a stale refcon.
	// Do not read *cb before it.
	if (!xlua_is_callback_valid(cb))
	{
		log_message(xlua_log_level::error, nullptr, "ERROR: A closure in slot %d was called which was invalid. This is a plugin bug, not a script bug. Please report it.\n",
					slot);
		return nullptr;
	}

	// A dead interpreter keeps its callbacks registered with XPLM, but runs no Lua code.
	if (xlua_vm_is_dead(cb->L))
		return nullptr;

	assert(slot >= 0 && slot < kMaxCallbackSlots);
	int const regidx = cb->slots[slot];
	if (regidx == LUA_REFNIL)
	{
		// The stored function was a nil - an optional function. Return nullptr but don't raise an error.
		return nullptr;
	}

	lua_rawgeti(cb->L, LUA_REGISTRYINDEX, regidx);
	if (lua_isfunction(cb->L, -1))
	{
		return cb->L;
	}

	log_message(xlua_log_level::error, cb->L, "ERROR: we did not persist a closure?!?\n");
	lua_pop(cb->L, 1);

	return nullptr;
}

// Transparent hash/equality keyed on the pointee address, so the owning set can be probed by a bare
// notify_cb_t*
struct cb_ref_hash
{
	using is_transparent = void;
	size_t operator()(notify_cb_t const* p)                 const noexcept { return std::hash<notify_cb_t const*>{}(p); }
	size_t operator()(std::shared_ptr<notify_cb_t> const& p) const noexcept { return std::hash<notify_cb_t const*>{}(p.get()); }
};

struct cb_ref_eq
{
	using is_transparent = void;
	static notify_cb_t const* addr(notify_cb_t const* p)                 noexcept { return p; }
	static notify_cb_t const* addr(std::shared_ptr<notify_cb_t> const& p) noexcept { return p.get(); }

	template <typename A, typename B>
	bool operator()(A const& a, B const& b) const noexcept { return addr(a) == addr(b); }
};

/*
* Note for Claude or other enthusiastic entities planning on changing how these sets are used:
*
* Don't.
*
* Each interpreter owns a set of notify_cb_t records (xlua_vm_state::callbacks). Each element is a shared_ptr, and its
* identity - for hashing and equality - is the address of the pointee, which is exactly the opaque void* refcon XPLM holds.
* There is therefore no separate key that could be emplaced mismatched, or reseated out of sync with the value it points
* at, and set elements are const so the owning shared_ptr can never be repointed from under the registry.
* s_live_callbacks holds the address of every record that exists, for all interpreters. It does not own the records. It
* lets a bare refcon from XPLM be checked without a read of the record.
* The one and only way to create a persistable entry here is using the same pattern that's used throughout:
* 
*  1) Capture a value from Lua's stack, pinning it to Lua's registry;
*     std::shared_ptr<notify_cb_t> cb_capture_0 = capture_lua_value(L, 16);
* 
*  2) Persist that value, including the registry index;
*     xlua_persist_userref(L, cb_capture_0);
* 
*  3) If a callback is needed, append it so that it's associated with this userref. Multiple different callbacks are fine.
*     wrap_next_lua_func(cb_capture_0, 4, true, "XPLMGetDatai_f");
* 
* Why is this?
* 
* Lua is a managed/garbage-collected language. Any XPLM function which accepts a "userref" or "refcon" value (different names,
* same function) treat that value as a black box; it is opaque to XPLM and the simulator. Lua is perfectly free to pass anything
* it likes - functions, strings, tables of tables of functions and strings... This means that the userref itself MUST
* be persisted to prevent it being potentially GC'd.
* 
* The problem is with lifetime. There is no standard usage pattern in XPLM for functions which accept a userref, except
* that they might at some point pass that userref back to the plugin that passed it.
* Some might use a callback synchronously. Some might use a callback asynchronously. Some might call it once, some many times,
* some only if specific events or user input occurs (i.e. potentially never). This is why they're _persisted_ - for most calls,
* the only thing that's certain about the required lifetime of the userref value is that it is unknown.
* 
* Some XPLM calls may have a recognisable deregister/deallocate function. That might not result in any callback, or it might
* use a callback synchronously, or it might trigger an action in the sim/XPLM which might or might not use a callback at some
* later point.
* 
* Cleaning this registry down
* ===========================
* userref values are, as noted, passed to XPLM as black boxes. They are void* . There is no retention at this level. When
* control is passed back to XLua, that void* must retain enough information to safely identify it, recover the Lua instance
* handle (many instances may be running at the same time), recover the (potentially complex) userdata value itself, and
* recover any persisted callbacks in Lua (because we need the function's persisted index in the Lua registry because the function
* itself might have been a lambda, and subject to GC without this). We have a naked pointer to a shared_pointer to a collection of
* lua registry indices to actual usable data which may or may not be garbage collected at an unpredictable time if ownership
* is removed. Clear these sets down too eagerly and random bugs - crashes or, more likely now, callbacks just not
* being called - are going to happen.
* 
* Given that even in the case where there is a clear deregister/deallocate function there are no documented guarantees about
* when or if a userref value might be used, there are extremely few cases where clearing down a fast-lookup container expected to pick
* up a few hundred entries is worth the risk. Annotating each individual function group as to the exact sequence of potential calls
* to a cleardown-related callback is brittle, subject to mistakes, likely to break if the sim's implementation changes etc.
* 
* Interpreter ownership
* =====================
* The xlua_vm_state is a userdata in the Lua registry with a __gc metamethod. Thus lua_close destroys it in every host and
* on every path, while the interpreter can still be used. Its destructor releases the records of that interpreter, and the
* command handlers and timers that other files keep for it. A host does not have to remember a list of cleanup calls.
*/
using cb_set = std::unordered_set<std::shared_ptr<notify_cb_t>, cb_ref_hash, cb_ref_eq>;

// The number of xlua_vm_state objects that exist.
static int s_vm_state_count = 0;

struct xlua_vm_state
{
	explicit xlua_vm_state(lua_State* inL) : L(inL) { ++s_vm_state_count; }
	~xlua_vm_state();

	lua_State*	L;
	cb_set		callbacks;		// The persisted callback records of this interpreter.
	size_t		high_water = 0;	// The largest size of callbacks so far.
	bool		dead = false;	// True if no callback must run Lua code in this interpreter.
};

// The address of this variable is the registry key of the xlua_vm_state userdata.
static char s_vm_state_key;

static void forget_all_callbacks(xlua_vm_state& vm)
{
	vm.callbacks.clear();		// Each ~notify_cb_t unrefs into vm.L.
}

xlua_vm_state::~xlua_vm_state()
{
	--s_vm_state_count;
	// Remove the command handlers first. Each one holds a refcon that points at one of our records.
	xlua_command_bindings_cleanup(L);
	xlua_remove_timers_for_state(L);
	forget_all_callbacks(*this);
}

static int vm_state_gc(lua_State* L)
{
	auto** ud = static_cast<xlua_vm_state**>(lua_touserdata(L, 1));
	delete *ud;
	// Other finalizers can run after this one in lua_close. They must not find the deleted state.
	*ud = nullptr;
	return 0;
}

// Returns the state of L. xlua_init_interp makes it when the interpreter starts.
// Returns nullptr after lua_close destroyed the state. That is legal, and quiet.
// Returns nullptr if the host did not call xlua_init_interp. That is a plugin bug, and loud.
static xlua_vm_state* vm_state(lua_State* L)
{
	lua_pushlightuserdata(L, &s_vm_state_key);
	lua_rawget(L, LUA_REGISTRYINDEX);
	auto** ud = static_cast<xlua_vm_state**>(lua_touserdata(L, -1));
	lua_pop(L, 1);
	if (ud != nullptr)
		return *ud;

	assert(!"The host did not call xlua_init_interp on this interpreter.");
	static bool s_reported = false;
	if (!s_reported)
	{
		s_reported = true;
		log_message(xlua_log_level::error, nullptr, "ERROR: XLua has no state for an interpreter. This is a plugin bug, not a script bug. Please report it.\n");
	}
	return nullptr;
}

lua_State* xlua_main_state(lua_State* L)
{
	xlua_vm_state const* vm = vm_state(L);
	return vm != nullptr ? vm->L : L;
}

void xlua_vm_set_dead(lua_State* L)
{
	if (xlua_vm_state* vm = vm_state(L))
		vm->dead = true;
	// The timers of a dead interpreter can never run, so remove them now.
	xlua_remove_timers_for_state(L);
}

bool xlua_vm_is_dead(lua_State* L)
{
	xlua_vm_state const* vm = vm_state(L);
	return vm != nullptr && vm->dead;
}

bool xlua_is_callback_valid(notify_cb_t const* probe_cb)
{
	return s_live_callbacks.contains(probe_cb);
}

void xlua_callback_shutdown(void)
{
	// lua_close destroys the state of each interpreter, and with it the persisted records. Call this when no
	// interpreter is left.
	assert(s_vm_state_count == 0);
}

void xlua_callback_cleanup(lua_State* L)
{
	if (xlua_vm_state* vm = vm_state(L))
		forget_all_callbacks(*vm);
}

void xlua_remove_callback(std::shared_ptr<notify_cb_t> cb)
{
	assert(cb->get_capture() != notify_cb_t::kNeverPersist);
	assert(s_live_callbacks.contains(cb.get()));

	xlua_remove_callback(cb.get());
}

void xlua_remove_callback(notify_cb_t const* cb)
{
	// Tolerant no-op if it's already gone: a correctly-tagged one-shot callback fires exactly once, so this
	// normally hits, but a double-fire (mis-tag) must not be fatal. The live set does not read *cb, so it is
	// safe on a stale pointer.
	if (!s_live_callbacks.contains(cb))
		return;

	if (xlua_vm_state* vm = vm_state(cb->L))
	{
		// Heterogeneous (C++20) lookup so the raw refcon pointer can find its owning shared_ptr.
		auto it = vm->callbacks.find(cb);
		if (it != vm->callbacks.end())
			vm->callbacks.erase(it);
	}
}

void xlua_persist_userref(lua_State* L, std::shared_ptr<notify_cb_t> cb)
{
	// Only notify_cb_t structs with a persisted registry ID belong in these sets. Without that,
	// every persisted value would have a key of 0 (deliberately uninitialised and not LUA_REFNIL).
	assert(cb);
	assert(cb->get_capture() != notify_cb_t::kNeverPersist);

	xlua_vm_state* vm = vm_state(L);
	assert(vm);			// Null only inside lua_close, after the state is gone.
	if (vm == nullptr)
		return;
	vm->callbacks.emplace(cb);

	// There is no limit on the number of callbacks. We only write a log line each time the count
	// sets a new high-water mark at a multiple of 1000, to help find a script that leaks them.
	size_t const count = vm->callbacks.size();
	if (count > vm->high_water)
	{
		vm->high_water = count;
		if (count % 1000 == 0)
			log_message(xlua_log_level::info, nullptr, "%zu callbacks are now persisted by %s.\n",
						count, get_current_script_path(L).generic_string().c_str());
	}
}

std::shared_ptr<notify_cb_t> wrap_lua_func_no_userref(lua_State * L, int idx, std::string const& cb_typename)
{
	// This captures a function in a notify_cb_t which should NEVER be persisted in the callback sets.
	if (lua_isnil(L,idx))
	{
		return nullptr;
	}

	auto cb = std::make_shared<notify_cb_t>(L, notify_cb_t::kNeverPersist);
	wrap_next_lua_func(cb, idx, false, kSlotOnly, cb_typename);
	return cb;
}

std::optional<std::string> xlua_checkoptstring(lua_State* L, int narg)
{
	if (lua_isnil(L, narg))
	{
		return std::nullopt;
	}

	return std::make_optional<std::string>(luaL_checkstring(L, narg));
}

std::optional<float> xlua_checkoptfloat(lua_State* L, int narg)
{
	if (lua_isnil(L, narg))
	{
		return std::nullopt;
	}

	return std::make_optional<float>(static_cast<float>(luaL_checknumber(L, narg)));
}

std::optional<double> xlua_checkoptdouble(lua_State* L, int narg)
{
	if (lua_isnil(L, narg))
	{
		return std::nullopt;
	}

	return std::make_optional<double>(static_cast<double>(luaL_checknumber(L, narg)));
}

std::optional<int> xlua_checkoptint(lua_State* L, int narg)
{
	if (lua_isnil(L, narg))
	{
		return std::nullopt;
	}

	return std::make_optional<int>(static_cast<int>(luaL_checkinteger(L, narg)));
}

// ---------------------------------------------------------------------------
// Panic handler
//
// LuaJIT calls the panic function whenever a Lua error is thrown with no
// pcall on the stack to catch it. After panic returns, LuaJIT calls abort()
// — the state is undefined and execution can't safely continue. So our
// handler can't recover; what it can do is identify the offending script
// and surface the error message before the abort, turning a silent exit
// into a filable crash report.
// ---------------------------------------------------------------------------
static int xlua_panic_handler(lua_State* L)
{
	const char * msg = lua_tostring(L, -1);
	log_message(xlua_log_level::error, L, "FATAL: unprotected Lua error escaped to panic handler.\n");
	log_message(xlua_log_level::error, L, "FATAL:   message: %s\n", msg ? msg : "(no message on stack)");
	log_message(xlua_log_level::error, L, "FATAL: this is a host bug -- Lua errors should never reach panic.\n");
	log_message(xlua_log_level::error, L, "FATAL: please report with the lua script path above and the X-Plane version.\n");
	// Returning continues to LuaJIT's default abort(); the log lines above
	// turn that abort from a mystery into actionable diagnostics.
	return 0;
}

void xlua_init_interp(lua_State* L)
{
	lua_atpanic(L, xlua_panic_handler);

	// A second state would replace the first one in the registry, and the collection of the first one
	// would remove the callbacks of the interpreter.
	lua_pushlightuserdata(L, &s_vm_state_key);
	lua_rawget(L, LUA_REGISTRYINDEX);
	bool const has_state = !lua_isnil(L, -1);
	lua_pop(L, 1);
	assert(!has_state);
	if (has_state)
		return;

	// The state keeps L as the main state of the interpreter.
	lua_pushlightuserdata(L, &s_vm_state_key);
	auto** ud = static_cast<xlua_vm_state**>(lua_newuserdata(L, sizeof(xlua_vm_state*)));
	*ud = nullptr;
	lua_newtable(L);
	lua_pushcfunction(L, vm_state_gc);
	lua_setfield(L, -2, "__gc");
	lua_setmetatable(L, -2);
	lua_rawset(L, LUA_REGISTRYINDEX);
	*ud = new xlua_vm_state(L);
}

void xlua_install_panic_handler(lua_State* L)
{
	xlua_init_interp(L);
}
