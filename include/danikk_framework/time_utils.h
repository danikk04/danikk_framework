#pragma once

#include <danikk_framework/danikk_framework.h>
#include <danikk_framework/string.h>

namespace danikk_framework
{
	inline constexpr int64 millisecondsPerSecond = 1000;
	inline constexpr int64 millisecondsPerMinute = 60000;
	inline constexpr int64 millisecondsPerHour = 3600000;
	inline constexpr int64 millisecondsPerDay = 86400000;
	inline constexpr int64 moscowUtcOffsetMs = 3 * millisecondsPerHour;

	// Returns the current Unix epoch time in milliseconds in UTC.
	int64 currentUtcMillis();

	// Returns a process-local monotonic clock value for measuring data freshness.
	int64 currentMonotonicMillis();

	// Parses a MOEX ISS calendar date or timestamp. Inputs without an explicit time part are
	// anchored to Moscow midnight, and all values are returned as UTC Unix epoch milliseconds.
	// Accepted forms: YYYY-MM-DD, YYYY-MM-DD HH:MM, YYYY-MM-DD HH:MM:SS and
	// YYYY-MM-DD HH:MM:SS.mmm. The date and time separator may also be 'T'.
	bool parseMoscowTimestampMs(const String& text, int64& resultUtcMs);

	// Formats a UTC timestamp in Moscow time as YYYY-MM-DD HH:MM:SS.
	String formatMoscowDateTime(int64 utcMs);

	// Formats a UTC timestamp in Moscow time as YYYY-MM-DD.
	String formatMoscowDate(int64 utcMs);
}
