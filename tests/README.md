# XLua tests

`xlua_tests` is one test program. It compiles all sources of the `xlua2` plugin and the committed glue in
`SDK/XLua_glue`, and links them with a fake of the X-Plane plugin API (XPLM). The tests then run XLua as
X-Plane does: they call the five plugin entry points, run frames, read datarefs and fire commands.

- `gen_xplm_stubs.py` writes a weak definition of each function in `SDK/CHeaders/XPLM`. It records the call
  and returns zero (see `stub_recorder.h`).
- `fake_xplm.cpp` gives the real definitions that the tests need: the log, the clock, datarefs, commands,
  flight loops, windows and paths. They override the weak stubs.
- `host.cpp` makes a temporary aircraft folder, starts XLua and does the checks that apply to all tests.
- `scripts/<name>/<name>.lua` are the Lua scripts that the tests load.

ctest runs each test case in its own process, because XLua keeps state in static variables.
The tests run on Linux and macOS. The weak stubs need a GCC or Clang linker, so Windows is not supported.

## Run the tests

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DXLUA_BUILD_TESTS=ON
cmake --build build --target xlua_tests
ctest --test-dir build --output-on-failure
```

On Linux, install `libgl1-mesa-dev` first, because the plugin target needs it at configure time.

## Run the tests with sanitizers

This build uses a LuaJIT with the system allocator and API checks, so AddressSanitizer also sees errors
in Lua objects:

```sh
tests/build_test_luajit.sh build-asan/luajit
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug -DXLUA_BUILD_TESTS=ON \
      -DXLUA_TEST_LUAJIT=$PWD/build-asan/luajit/src/libluajit.a \
      "-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer" \
      "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined"
cmake --build build-asan --target xlua_tests
ctest --test-dir build-asan --output-on-failure
```

## The mobile link check

The mobile build of X-Plane compiles the XLua 1 sources with `MOBILE=1` and without the glue. The
`xlua_mobile_check` target compiles and links the same sources, so that a change that needs a symbol of
the desktop sources fails:

```sh
cmake --build build --target xlua_mobile_check
```

The list of sources is in `tests/CMakeLists.txt`. `tests/mobile/xmap.h` stands in for a file class that
X-Plane gives to `module.cpp` in the mobile build. The program does not run.

## See the line coverage

```sh
tests/coverage.sh build/cov
```

The script builds the tests with Clang coverage, runs them, and writes the line coverage of `src/` and
`SDK/XLua_glue/`. The report for each file is in `build/cov/coverage.txt`, and the lines that no test
runs are in `build/cov/coverage_html/index.html`. The coverage does not change a test result. Use it to
find code that no test runs.

## Add a test script

A test script is a normal XLua script in its own folder:

```
tests/scripts/<name>/<name>.lua
```

- The folder name and the file name must be the same. XLua loads `scripts/<name>/<name>.lua`.
- For an XLua 2 script, write `--[[ XLua 2.0 ]]` on the first line. Without it, XLua runs the script with
  the XLua 1 rules (the `init.lua` namespace, `print`, callouts such as `after_physics`).
- Use dataref and command names that start with `xluatest/`. Do not use a name of a real X-Plane
  dataref or command.
- A script that checks itself counts its checks, writes `XLUATEST <name>: FAIL <what>` for each failed
  check, and then writes one line `XLUATEST <name>: DONE pass=<n> fail=<n>`. An XLua 2 script writes with
  `XPLMDebugString`, an XLua 1 script with `print`.
- A script that checks itself must also drive itself: it fires its own commands and reads its own
  datarefs, and it uses a flight loop or a timer to run its steps. Then other hosts of XLua 2 scripts
  can run it too.
- Write the comments of a script so that a reader knows what it does without the test file.

## Add a test case

1. Add a `TEST_CASE` to a `tests/test_<area>.cpp` file. If you add a new file, add it to the
   `add_executable` list in `tests/CMakeLists.txt`. The list is explicit.
2. Make one host object, with the scripts that the test needs:
   - `xlua_plugin` runs the whole plugin through its five entry points. Call `start()`, then
     `run_frames(n)`. Use `disable()` and `enable()` for a reload.
   - `module_host` makes modules directly. Use it only for a test that closes one script while another
     one runs (`close()`). It pumps the XLua timers itself, and it checks after each frame that the Lua
     stack of each module is as deep as after `load()`.
3. Do the steps and the checks. Use the fake XPLM as another plugin would: `fake::command_once`,
   `get_int`, `XPLMGetDatavf` and so on. `fake::command_handlers()`, `fake::flight_loops()`,
   `fake::datarefs()` and `fake::windows()` give the raw callbacks and refcons that XPLM holds, for a test
   that calls a stale callback. `fake::last_callback("<XPLM function>")` gives the callback and refcon that
   XLua gave to some other XPLM functions, for example `XPLMControlCamera`, so that the test can call them
   as XPLM would.
4. For a script that checks itself, call `check_script_result("<name>", <expected pass count>)`. Give
   the exact count, so that a check that did not run is a failure.
5. Call `finish()` at the end. It closes the scripts and checks that:
   - no command handler stays registered, of a script or of the plugin. If the test registers its own
     handler, it must unregister it before `finish()`;
   - each flight loop and dataref accessor that XPLM still holds returns zero and runs no Lua code;
   - the log has no line that shows a defect in XLua. If the test expects such a line, call
     `allow_log("<text>")` before. The allowance is for the whole test.

Rules:

- Do not put a comma in a `TEST_CASE` name. The ctest filter splits names at commas.
- Each test case runs in its own process, but `SECTION` and `GENERATE` run in the same process. XLua
  and the fake keep state in static variables, so a second start in the same process is not clean. Do
  not use them to start XLua again. Write a helper function and call it from several `TEST_CASE`s.
- A test must fail if the code that it names is broken. Check this one time: break the code on purpose,
  run the test, and revert the break.

## Limits of the fake XPLM

- Each XPLM function that `fake_xplm.cpp` does not define is a weak stub. It records the call and returns
  zero. Out parameters stay as they are. A plugin ID of zero is X-Plane itself, and a null handle can be
  a valid "not found" value, so check what XLua does with zero before you rely on a stub. To give a
  function behavior, define it in `fake_xplm.cpp`, and copy what XPLM does.
- A test can arm a weak stub with `stub::arm`. An armed stub returns a known value and writes a known value
  into each output parameter. It writes into a `char` buffer only if the header gives its size, and it does
  not write into an array of strings. `stub::on_out_string` lets a test write into a `char` buffer.
  `stub::last_call` gives a copy of the last call, with the arguments by the names of the C parameters.
- There is one plugin. While it is disabled, the fake does not call its flight loops, command handlers
  or window draw callbacks, as XPLM does. It always calls dataref accessors.
- `XPLMFindDataRef` finds only registered datarefs and four sim datarefs: the sim time
  (`sim/time/total_running_time_sec`), the network time, the frame period and `sim/time/is_in_replay`.
  The network time is the sim time, so the fake has one clock only. `fake::set_replay` sets the replay
  flag, and `fake::run_frame(0)` is a frame of a paused sim. To test the datarefs of X-Plane or of another
  plugin, register them in the test with `XPLMRegisterDataAccessor`. XLua cannot see a difference.
- The fake keeps the first registration of a dataref name, as XPLM does. A script that does not
  unregister its accessor in `XPluginDisable` gets the old accessor back after an enable.
- The old flight loop API (`XPLMRegisterFlightLoopCallback`) is not faked.
- As in X-Plane, `XPLMCommandBegin` and `XPLMCommandOnce` send the begin phase and then one continue phase
  at once. A command is held down from `XPLMCommandBegin` to `XPLMCommandEnd`. While it is held, each frame
  sends its continue phase, as XPLM does. The order of these phases and the flight loops in a frame is not
  verified against X-Plane.
- `XPLMReloadThisPlugin` does not reload the plugin. `fake::reload_calls()` counts the requests.
- Windows keep the geometry that they were made with. Mouse, keyboard and texture functions are stubs.
- `XPLMReturnString` keeps a copy of its string, as XPLM does. The weak stub would return null, and then a
  callback that returns a string would always give X-Plane its error value.

## XLua 1 usage shapes

Many aircraft scripts use XLua 1. These are the ways in which they use the API, and the tests that check
each one. When a defect in XLua 1 is found, add its shape here with a test.

| Shape | Test case |
|---|---|
| `create_dataref` of each type, with and without a handler | XLua 1 datarefs and commands and timers work from both sides; XLua 1 datarefs of each type work from both sides |
| Writes through XPLM of each type into a dataref of the script | XLua 1 datarefs of each type work from both sides; XLua 1 dataref shapes of aircraft scripts work from both sides |
| Int, float, double, array and data datarefs of another plugin | XLua 1 datarefs of each type work from both sides; XLua 1 dataref shapes of aircraft scripts work from both sides |
| An array element found by the name `<array>[<index>]` | XLua 1 dataref shapes of aircraft scripts work from both sides; XLua 1 scripts share datarefs in both load orders |
| A whole Lua table assigned to an array dataref, also one that another plugin registered late | XLua 1 dataref shapes of aircraft scripts work from both sides; XLua 1 whole table assignment works for a late array dataref after a read |
| Datarefs that another plugin registers after the scripts load | XLua 1 dataref shapes of aircraft scripts work from both sides |
| A dataref that nobody registers | XLua 1 dataref shapes of aircraft scripts work from both sides |
| Datarefs that one script creates and another script finds, in both load orders | XLua 1 scripts share datarefs in both load orders |
| Command handlers with `(phase, duration)`, and the continue phase of a held command | XLua 1 command handlers and command objects work as aircraft use them |
| `once`, `start` and `stop` of a command object, also for a command that does not exist | XLua 1 command handlers and command objects work as aircraft use them; XLua 1 command objects of a missing command give an error that names it |
| `replace_command` and `wrap_command` | XLua 1 datarefs and commands and timers work from both sides; XLua 1 command handlers and command objects work as aircraft use them |
| `filter_command`, also after a reload | XLua 1 filter_command blocks a command while the filter returns false; A reload removes the XLua 1 filter_command handler before the script runs again |
| The callouts, `IN_REPLAY` and `SIM_PERIOD` | XLua 1 callouts follow the aircraft and flight events; An XLua 1 script and an XLua 2 script start and run with no error |
| Timers: interval, one shot, a timer that schedules or stops itself, a timer that is moved | XLua 1 datarefs and commands and timers work from both sides; XLua 1 timers reschedule and stop themselves as aircraft use them |
| `dofile` with shared globals, a subfolder, a missing file, and a file with a syntax error | XLua 1 dofile runs the files of a script in its namespace; XLua 1 dofile of a missing file is an error that names the file; XLua 1 dofile of a file with a syntax error is an error that names the file |
| Global tables of state, functions and datarefs, and `raw_table` | XLua 1 global tables keep fields and functions and raw tables stay plain |
| `XLuaReloadOnFlightChange` | XLuaReloadOnFlightChange reloads the plugin at a new flight and not at the first one |
| `get_timer_remaining`, `make_prop`, `real_table`, `print` and `dump`, and the timer functions for a function with no timer | XLua 1 helper functions work as documented |

## The generated XLua 2 test

`gen_glue_calls.py` reads the Lua headers in `deploy/include` and lists each XLua 2 function with its Lua
parameters and results. `test_glue_calls.cpp` calls each function with a different known value for each
parameter, and checks that the XPLM stub got each value in the C parameter of the same name. The armed
stub returns known values, and the test checks them in the results of the call. Each function that the
test calls must reach its stub. A second test calls each function with a boolean result without arming
its stub, and the result must be false. So the test checks each
function that only converts its arguments and calls XPLM. When the glue or the headers change, the list
changes with them.

The test does not call these functions:
- A function with a parameter that the test cannot make from the header: a callback, a struct table, an
  array, `any` or `userdata`. Write a test for each such pattern.
- A function that `fake_xplm.cpp` defines. Other tests check it with the behavior of the fake.
- An XLua helper (`XLua...`). It has its own tests.
- A function in `kHeaderMismatch`: its Lua header does not match the glue. Remove the function from that
  list when its header is fixed.

## Run the Linux jobs on a Mac

The GitHub jobs run on `ubuntu-22.04` x86_64. To run the same steps in Docker:

```sh
docker run --rm -it --platform linux/amd64 -v "$PWD":/src:ro ubuntu:22.04 bash
apt-get update && apt-get install -y g++ make cmake python3 libgl1-mesa-dev
cp -R /src /work && cd /work
# Then the commands of "Run the tests" or "Run the tests with sanitizers".
```

The emulated container is not the same as the GitHub runner. For example, LeakSanitizer stopped the
build of the test LuaJIT on GitHub but not in the container.
