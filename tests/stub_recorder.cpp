#include "stub_recorder.h"

#include <algorithm>
#include <map>
#include <set>

namespace stub {
namespace {

struct state {
	std::vector<call>					calls;
	std::set<std::string, std::less<>>	armed;
	std::map<std::string, std::function<void(char*)>, std::less<>> writers;
};

// Made on first use, because XLua can call XPLM from static initializers.
state& S()
{
	static state* s = new state;
	return *s;
}

} // namespace

std::vector<call>& calls() { return S().calls; }

std::optional<call> last_call(std::string_view function)
{
	auto const& c = S().calls;
	for (auto it = c.rbegin(); it != c.rend(); ++it)
		if (it->function == function)
			return *it;
	return std::nullopt;
}

char* return_buffer()
{
	static char buffer[] = "ret";
	std::copy(return_string, return_string + sizeof(buffer), buffer);
	return buffer;
}

void arm(std::string_view function, bool armed)
{
	if (armed)
		S().armed.emplace(function);
	else if (auto it = S().armed.find(function); it != S().armed.end())
		S().armed.erase(it);
}

bool is_armed(std::string_view function) { return S().armed.find(function) != S().armed.end(); }

void clear()
{
	S().calls.clear();
	S().armed.clear();
	S().writers.clear();
}

void on_out_string(std::string_view function, std::string_view param, std::function<void(char*)> writer)
{
	S().writers[std::string(function) + "/" + std::string(param)] = std::move(writer);
}

void write_out_string(std::string_view function, std::string_view param, char* buffer)
{
	auto it = S().writers.find(std::string(function) + "/" + std::string(param));
	if (it != S().writers.end())
		it->second(buffer);
}

recorder::recorder(char const* function) : m_armed(is_armed(function))
{
	m_call.function = function;
}

recorder::~recorder()
{
	S().calls.push_back(std::move(m_call));
}

} // namespace stub
