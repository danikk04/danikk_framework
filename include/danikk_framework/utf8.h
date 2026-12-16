#pragma once

#include <danikk_framework/danikk_framework.h>
#include <danikk_framework/string.h>

namespace danikk_framework
{
	inline uint8 utf8SequenceLength(uint8 firstByte)
	{
		if ((firstByte & 0x80) == 0) return 1;
		if ((firstByte & 0xE0) == 0xC0) return 2;
		if ((firstByte & 0xF0) == 0xE0) return 3;
		if ((firstByte & 0xF8) == 0xF0) return 4;
		return 1;
	}

	inline index_t nextUtf8Index(const String& text, index_t index)
	{
		const index_t length = text.length();
		if (index >= length)
		{
			return length;
		}

		const index_t next = index + utf8SequenceLength(static_cast<uint8>(text[index]));
		return next < length ? next : length;
	}

	inline index_t previousUtf8Index(const String& text, index_t index)
	{
		const index_t length = text.length();
		if (length == 0 || index == 0)
		{
			return 0;
		}

		index_t previous = index < length ? index - 1 : length - 1;
		while (previous > 0 && (static_cast<uint8>(text[previous]) & 0xC0) == 0x80)
		{
			previous--;
		}
		return previous;
	}

	inline index_t utf8CodePointCountBefore(const String& text, index_t byteIndex)
	{
		const index_t limit = byteIndex < text.length() ? byteIndex : text.length();
		index_t count = 0;
		index_t index = 0;
		while (index < limit)
		{
			index = nextUtf8Index(text, index);
			count++;
		}
		return count;
	}

	inline index_t utf8CodePointCount(const String& text)
	{
		return utf8CodePointCountBefore(text, text.length());
	}
}
