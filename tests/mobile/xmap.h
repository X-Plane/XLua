// A stand-in for the file map class that X-Plane gives to module.cpp in the mobile build. It has only the
// members that module.cpp uses. The mobile check links with it, but does not run.

#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>

class xmap_class {
public:
	explicit xmap_class(std::string const& path)
	{
		if (FILE* f = fopen(path.c_str(), "rb"))
		{
			fseek(f, 0, SEEK_END);
			m_size = static_cast<size_t>(ftell(f));
			fseek(f, 0, SEEK_SET);
			m_buffer = static_cast<char*>(malloc(m_size));
			if (m_buffer != nullptr && fread(m_buffer, 1, m_size, f) != m_size)
			{
				free(m_buffer);
				m_buffer = nullptr;
			}
			fclose(f);
		}
	}
	~xmap_class() { free(m_buffer); }
	xmap_class(xmap_class const&) = delete;
	xmap_class& operator=(xmap_class const&) = delete;

	bool exists() const { return m_buffer != nullptr; }
	char const* begin() const { return m_buffer; }
	size_t size() const { return m_size; }

private:
	char*	m_buffer = nullptr;
	size_t	m_size = 0;
};
