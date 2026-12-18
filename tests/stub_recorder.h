// Records the calls to the generated XPLM stubs (see gen_xplm_stubs.py), so that a test can check the
// values that XLua gave to XPLM.
//
// Each stub records its name and each argument, by the name of the C parameter. An armed stub also
// returns a known value, and writes a known value into each output parameter. A stub that is not armed
// returns zero and writes nothing, as before. The known values come from the position of the parameter,
// so that a test can tell the parameters apart.

#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace stub {

enum class kind {
	integer,		// An integral or enum value.
	number,			// A float or double value.
	string,			// A const char* input.
	out_string,		// A char output buffer. An armed stub writes out_string_value() into it, if its size is known.
	out_integer,	// A pointer to an integral output.
	out_number,		// A pointer to a float or double output.
	out_pointer,	// A pointer to a pointer output, for example a handle.
	out_text,		// A pointer to a const char* output. An armed stub writes out_text_value.
	pointer,		// Any other pointer: a handle, a struct, an array, a char* array or a callback.
	other,			// A struct by value.
};

struct arg {
	std::string		name;
	int				position = 0;	// 0 for the first parameter.
	kind			type = kind::other;
	std::int64_t	integer = 0;
	double			number = 0;
	std::string		text;
	void const*		pointer = nullptr;
	int				size = 0;		// The size of a char buffer from its declaration, or 0 if it is not known.
};

// The type of the value that a stub returns.
enum class result_kind { none, integer, number, string, pointer };

struct call {
	std::string			function;
	std::vector<arg>	args;
	result_kind			result = result_kind::none;
};

// All calls to the stubs, oldest first.
std::vector<call>& calls();
// A copy of the last call to this function. The next stub call can move the calls in memory.
std::optional<call> last_call(std::string_view function);

// Arms or disarms a stub. clear() forgets all calls and disarms all stubs.
void arm(std::string_view function, bool armed = true);
bool is_armed(std::string_view function);
void clear();

// Sets a function that an armed stub calls with the pointer of this char* output, so that a test can
// write into a buffer of a known size. clear() removes it.
void on_out_string(std::string_view function, std::string_view param, std::function<void(char*)> writer);
void write_out_string(std::string_view function, std::string_view param, char* buffer);

// The known values of an armed stub.
inline std::int64_t	out_integer(int position)	{ return 70 + position; }
inline double		out_number(int position)	{ return position + 0.25; }
inline void*		out_pointer(int position)	{ return reinterpret_cast<void*>(0x2000 + 16 * position); }
inline constexpr char const*	out_text_value = "out";
// The text that an armed stub writes into a char buffer of this size, cut to fit with its terminator.
inline std::string out_string_value(int position, int size)
{
	std::string const text = "o" + std::to_string(position);
	return size > 0 ? text.substr(0, static_cast<size_t>(size - 1)) : std::string();
}
inline constexpr std::int64_t	return_integer = 7;
inline constexpr double			return_number = 2.5;
inline void*					return_pointer() { return reinterpret_cast<void*>(0x3000); }
inline constexpr char const*	return_string = "ret";
// A writable copy of return_string, for a stub that returns char*.
char* return_buffer();

// The recorder of one stub call. The generated stub makes one, records each argument, and returns
// result<T>().
class recorder {
public:
	explicit recorder(char const* function);

	// size is the size of a char buffer from its declaration, for example 32 for char outID[32].
	template <typename T>
	void add(char const* name, T value, int size = 0)
	{
		using U = std::remove_cv_t<T>;
		arg a;
		a.name = name;
		a.position = m_position++;
		if constexpr (std::is_same_v<U, char const*>)
		{
			a.type = kind::string;
			a.text = value ? value : "<null>";
			a.pointer = value;
		}
		else if constexpr (std::is_same_v<U, char*>)
		{
			a.type = kind::out_string;
			a.pointer = value;
			a.size = size;
			if (m_armed && value)
			{
				if (size > 0)
				{
					std::string const text = out_string_value(a.position, size);
					std::copy(text.begin(), text.end(), value);
					value[text.size()] = 0;
				}
				write_out_string(m_call.function, name, value);
			}
		}
		else if constexpr (std::is_integral_v<U> || std::is_enum_v<U>)
		{
			a.type = kind::integer;
			a.integer = static_cast<std::int64_t>(value);
		}
		else if constexpr (std::is_floating_point_v<U>)
		{
			a.type = kind::number;
			a.number = value;
		}
		else if constexpr (std::is_pointer_v<U>)
		{
			using P = std::remove_pointer_t<U>;
			a.pointer = reinterpret_cast<void const*>(value);
			if constexpr (std::is_function_v<P> || std::is_const_v<P> || std::is_void_v<P>)
			{
				a.type = kind::pointer;
			}
			else if constexpr (std::is_integral_v<P> || std::is_enum_v<P>)
			{
				// The pointer can also give an optional input. Record its value before the write.
				a.type = kind::out_integer;
				if (value)
					a.integer = static_cast<std::int64_t>(*value);
				if (m_armed && value)
					*value = static_cast<P>(out_integer(a.position));
			}
			else if constexpr (std::is_floating_point_v<P>)
			{
				a.type = kind::out_number;
				if (value)
					a.number = *value;
				if (m_armed && value)
					*value = static_cast<P>(out_number(a.position));
			}
			else if constexpr (std::is_same_v<std::remove_cv_t<P>, char const*>)
			{
				a.type = kind::out_text;
				if (m_armed && value)
					*value = out_text_value;
			}
			else if constexpr (std::is_same_v<std::remove_cv_t<P>, char*>)
			{
				// An array of strings, for example the file names of XPLMGetDirectoryContents. A made-up
				// pointer would be read as a string, so the stub does not write into it.
				a.type = kind::pointer;
			}
			else if constexpr (std::is_pointer_v<P>)
			{
				a.type = kind::out_pointer;
				if (m_armed && value)
					*value = reinterpret_cast<P>(out_pointer(a.position));
			}
			else
			{
				a.type = kind::pointer;
			}
		}
		m_call.args.push_back(std::move(a));
	}

	template <typename T>
	T result()
	{
		if constexpr (std::is_same_v<T, char const*> || std::is_same_v<T, char*>)
			m_call.result = result_kind::string;
		else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
			m_call.result = result_kind::integer;
		else if constexpr (std::is_floating_point_v<T>)
			m_call.result = result_kind::number;
		else if constexpr (std::is_pointer_v<T>)
			m_call.result = result_kind::pointer;
		if (!m_armed)
			return T{};
		if constexpr (std::is_same_v<T, char const*>)
			return return_string;
		else if constexpr (std::is_same_v<T, char*>)
			return return_buffer();
		else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
			return static_cast<T>(return_integer);
		else if constexpr (std::is_floating_point_v<T>)
			return static_cast<T>(return_number);
		else if constexpr (std::is_pointer_v<T>)
			return reinterpret_cast<T>(return_pointer());
		else
			return T{};
	}

	~recorder();

private:
	call	m_call;
	int		m_position = 0;
	bool	m_armed = false;
};

} // namespace stub
