// A small fake of the X-Plane plugin API (XPLM) for the XLua tests.
//
// fake_xplm.cpp defines the XPLM functions that XLua needs to run scripts: the
// log, the clock, datarefs, commands, flight loops, windows and paths. The
// linker uses these definitions instead of the weak no-op stubs that
// gen_xplm_stubs.py writes for all other XPLM functions.
//
// The fake copies the behavior of XPLM where a script can see it. It does not
// call the flight loops, command handlers or windows of a disabled plugin.

#pragma once

#include "XPLMDataAccess.h"
#include "XPLMDisplay.h"
#include "XPLMPanelGraphics.h"
#include "XPLMProcessing.h"
#include "XPLMScenery.h"
#include "XPLMUtilities.h"

#include <string>
#include <string_view>
#include <vector>

namespace fake {

// The text of all XPLMDebugString calls.
std::string const& log();
size_t log_count(std::string_view text);

// The plugin under test. The host changes this flag in XPluginEnable and XPluginDisable.
void set_plugin_enabled(bool enabled);

// The folder that XPLMGetSystemPath gives. It ends with a separator.
void set_system_path(std::string const& path);

// The value of sim/time/is_in_replay. It is false at the start.
void set_replay(bool replay);

// The number of XPLMReloadThisPlugin calls. The fake does not reload the plugin.
size_t reload_calls();

// Moves the sim clock by dt seconds, sends the continue phase of each command that is held down, then calls
// each flight loop that is due. A dt of zero is a paused sim: the frame period is zero.
void run_frame(float dt = 0.05f);

// Runs the begin, continue and end phase of a command, as XPLMCommandOnce does in X-Plane. Returns false if
// there is no command with this name.
bool command_once(char const* name);

struct command_handler {
	XPLMCommandRef			cmd;
	XPLMCommandCallback_f	func;
	int						before;
	void*					refcon;
};
std::vector<command_handler> const& command_handlers();
size_t command_handler_count(char const* command_name);
size_t unregister_command_handler_calls();

struct flight_loop {
	XPLMCreateFlightLoop_t	params;
	bool					destroyed = false;
	bool					scheduled = false;
	// A positive interval is in seconds (next_time), a negative interval is in frames (next_cycle). So a loop
	// that runs each frame also runs in a frame of a paused sim, as in X-Plane.
	bool					in_frames = false;
	double					next_time = 0;
	int						next_cycle = 0;
};
std::vector<flight_loop*> const& flight_loops();

struct dataref {
	std::string			name;
	bool				registered = false;	// True while an accessor is registered.
	XPLMDataTypeID		types = xplmType_Unknown;
	bool				writable = false;
	XPLMGetDatai_f		geti = nullptr;
	XPLMSetDatai_f		seti = nullptr;
	XPLMGetDataf_f		getf = nullptr;
	XPLMSetDataf_f		setf = nullptr;
	XPLMGetDatad_f		getd = nullptr;
	XPLMSetDatad_f		setd = nullptr;
	XPLMGetDatavi_f		getvi = nullptr;
	XPLMSetDatavi_f		setvi = nullptr;
	XPLMGetDatavf_f		getvf = nullptr;
	XPLMSetDatavf_f		setvf = nullptr;
	XPLMGetDatab_f		getb = nullptr;
	XPLMSetDatab_f		setb = nullptr;
	void*				read_refcon = nullptr;
	void*				write_refcon = nullptr;
};
std::vector<dataref*> const& datarefs();

struct window {
	XPLMCreateWindow_t	params;
	bool				destroyed = false;
};
std::vector<window*> const& windows();
// Calls the draw callback of each window that exists, as XPLM does each frame.
void draw_windows();

// A callback and refcon that XLua gave to an XPLM function that keeps them. The fake does not call the
// callback. A test calls it, as XPLM would.
struct callback {
	void*	func = nullptr;
	void*	refcon = nullptr;
};
// The last callback that XLua gave to this XPLM function: "XPLMControlCamera", "XPLMLoadObjectAsync",
// "XPLMLookupObjects" or "XPLMWindowAddBrowserFunction". Both values are null if there was no call.
callback last_callback(std::string_view xplm_function);

// XPLMLoadObject gives one handle for each path.
XPLMObjectRef object(char const* path);

// XPLMLookupObjects calls the enumerator one time for each of these paths, and then returns the count.
inline char const* const lookup_paths[] = { "lookup/a.obj", "lookup/b.obj" };

// The number of XPLMReturnString calls with a string that is not null.
size_t return_string_calls();

// The arguments of the last XPLMMapDisplayScaleMeter call.
struct map_scale_args {
	int					calls = 0;
	XPLMMapDrawInfo_t	info = {};
	bool				has_overrides = false;
	XPLMMapCustomData_t	overrides = {};
};
map_scale_args const& map_scale();

} // namespace fake
