#pragma once

#include <string_view>

namespace danikk_framework
{
	// ASCII-only helpers intentionally leave non-ASCII bytes unchanged.
	inline char asciiLower(char value)
	{
		return value >= 'A' && value <= 'Z'
			? static_cast<char>(value + ('a' - 'A'))
			: value;
	}

	inline char asciiUpper(char value)
	{
		return value >= 'a' && value <= 'z'
			? static_cast<char>(value - ('a' - 'A'))
			: value;
	}

	inline bool equalsAsciiIgnoreCase(
		std::string_view value,
		std::string_view expected)
	{
		if (value.size() != expected.size())
		{
			return false;
		}
		for (std::string_view::size_type index = 0; index < value.size(); index++)
		{
			if (asciiLower(value[index]) != asciiLower(expected[index]))
			{
				return false;
			}
		}
		return true;
	}

	inline bool containsAsciiIgnoreCase(
		std::string_view value,
		std::string_view expected)
	{
		if (expected.empty())
		{
			return true;
		}
		if (value.size() < expected.size())
		{
			return false;
		}

		for (std::string_view::size_type start = 0;
			start + expected.size() <= value.size();
			start++)
		{
			bool matches = true;
			for (std::string_view::size_type offset = 0;
				offset < expected.size();
				offset++)
			{
				if (asciiLower(value[start + offset])
					!= asciiLower(expected[offset]))
				{
					matches = false;
					break;
				}
			}
			if (matches)
			{
				return true;
			}
		}
		return false;
	}
}
