// XLua 1 commands: handler phases and durations, the command object functions, and wrap_command on a
// command of another plugin.

#include "host.h"
#include "fake_xplm.h"

#include "XPLMUtilities.h"

#include <catch2/catch_amalgamated.hpp>

namespace {

// The phases of a command that the handler of the other plugin saw.
struct phase_counts {
	int begin = 0;
	int cont = 0;
	int end = 0;
};

int count_phases(XPLMCommandRef, XPLMCommandPhase phase, void* refcon)
{
	auto* c = static_cast<phase_counts*>(refcon);
	if (phase == xplm_CommandBegin) ++c->begin;
	if (phase == xplm_CommandContinue) ++c->cont;
	if (phase == xplm_CommandEnd) ++c->end;
	return 1;
}

} // namespace

TEST_CASE("XLua 1 command handlers and command objects work as aircraft use them")
{
	xlua_plugin xlua({ "xlua1_commands" });

	// The commands of another plugin, each with an "after" handler of the test that counts the phases.
	char const* const names[] = { "xluatest/other/count", "xluatest/other/wrapped" };
	phase_counts counts[2];
	XPLMCommandRef cmds[2];
	for (int i = 0; i < 2; ++i)
	{
		cmds[i] = XPLMCreateCommand(names[i], "");
		XPLMRegisterCommandHandler(cmds[i], count_phases, 0, &counts[i]);
	}

	xlua.start();
	xlua.run_frames(6);
	check_script_result("xlua1_commands", 9);

	// once and the start and stop pair reach the handler of the other plugin.
	CHECK(counts[0].begin == 2);
	CHECK(counts[0].cont == 6);
	CHECK(counts[0].end == 2);
	// wrap_command lets the command go on to the other handlers.
	CHECK(counts[1].begin == 1);
	CHECK(counts[1].end == 1);

	for (int i = 0; i < 2; ++i)
		XPLMUnregisterCommandHandler(cmds[i], count_phases, 0, &counts[i]);
	xlua.finish();
}
