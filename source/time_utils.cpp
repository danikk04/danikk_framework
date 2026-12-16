#include <danikk_framework/time_utils.h>

#include <chrono>
#include <cstdio>

namespace danikk_framework
{
	int64 currentUtcMillis()
	{
		const std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
		const std::chrono::milliseconds elapsed =
			std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
		return static_cast<int64>(elapsed.count());
	}

	int64 currentMonotonicMillis()
	{
		const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
		const std::chrono::milliseconds elapsed =
			std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
		return static_cast<int64>(elapsed.count());
	}

	bool parseMoscowTimestampMs(const String& text, int64& resultUtcMs)
	{
		resultUtcMs = 0;
		const count_t length = text.size();
		if (length < 10 || text[4] != '-' || text[7] != '-')
		{
			return false;
		}

		int32 year = 0;
		for (index_t index = 0; index < 4; index++)
		{
			const char symbol = text[index];
			if (symbol < '0' || symbol > '9')
			{
				return false;
			}
			year = year * 10 + static_cast<int32>(symbol - '0');
		}

		int32 month = 0;
		for (index_t index = 5; index < 7; index++)
		{
			const char symbol = text[index];
			if (symbol < '0' || symbol > '9')
			{
				return false;
			}
			month = month * 10 + static_cast<int32>(symbol - '0');
		}

		int32 day = 0;
		for (index_t index = 8; index < 10; index++)
		{
			const char symbol = text[index];
			if (symbol < '0' || symbol > '9')
			{
				return false;
			}
			day = day * 10 + static_cast<int32>(symbol - '0');
		}

		index_t cursor = 10;
		int32 hour = 0;
		int32 minute = 0;
		int32 second = 0;
		int32 millisecond = 0;

		if (cursor < length)
		{
			if (text[cursor] != ' ' && text[cursor] != 'T')
			{
				return false;
			}
			cursor++;
			if (cursor + 5 > length || text[cursor + 2] != ':')
			{
				return false;
			}

			for (index_t index = 0; index < 2; index++)
			{
				const char symbol = text[cursor + index];
				if (symbol < '0' || symbol > '9')
				{
					return false;
				}
				hour = hour * 10 + static_cast<int32>(symbol - '0');
			}

			for (index_t index = 3; index < 5; index++)
			{
				const char symbol = text[cursor + index];
				if (symbol < '0' || symbol > '9')
				{
					return false;
				}
				minute = minute * 10 + static_cast<int32>(symbol - '0');
			}
			cursor += 5;

			if (cursor < length)
			{
				if (text[cursor] != ':' || cursor + 3 > length)
				{
					return false;
				}
				cursor++;
				for (index_t index = 0; index < 2; index++)
				{
					const char symbol = text[cursor + index];
					if (symbol < '0' || symbol > '9')
					{
						return false;
					}
					second = second * 10 + static_cast<int32>(symbol - '0');
				}
				cursor += 2;

				if (cursor < length)
				{
					if (text[cursor] != '.')
					{
						return false;
					}
					cursor++;

					int32 fractionDigits = 0;
					while (cursor < length && fractionDigits < 3)
					{
						const char symbol = text[cursor];
						if (symbol < '0' || symbol > '9')
						{
							return false;
						}
						millisecond = millisecond * 10 + static_cast<int32>(symbol - '0');
						fractionDigits++;
						cursor++;
					}

					if (fractionDigits == 0 || cursor != length)
					{
						return false;
					}
					while (fractionDigits < 3)
					{
						millisecond *= 10;
						fractionDigits++;
					}
				}
			}
		}

		if (cursor != length || hour > 23 || minute > 59 || second > 59)
		{
			return false;
		}

		const std::chrono::year_month_day calendar{
			std::chrono::year{year},
			std::chrono::month{static_cast<uint32>(month)},
			std::chrono::day{static_cast<uint32>(day)}};
		if (!calendar.ok())
		{
			return false;
		}

		const std::chrono::sys_days calendarDay{calendar};
		const std::chrono::sys_time<std::chrono::milliseconds> moscowTime{
			std::chrono::duration_cast<std::chrono::milliseconds>(calendarDay.time_since_epoch())
			+ std::chrono::hours{hour}
			+ std::chrono::minutes{minute}
			+ std::chrono::seconds{second}
			+ std::chrono::milliseconds{millisecond}};
		const std::chrono::sys_time<std::chrono::milliseconds> utcTime =
			moscowTime - std::chrono::milliseconds{moscowUtcOffsetMs};
		resultUtcMs = static_cast<int64>(utcTime.time_since_epoch().count());
		return true;
	}

	String formatMoscowDateTime(int64 utcMs)
	{
		if (utcMs > INT64_MAX - moscowUtcOffsetMs
			|| utcMs < INT64_MIN + moscowUtcOffsetMs)
		{
			return String();
		}

		const int64 moscowMs = utcMs + moscowUtcOffsetMs;
		const std::chrono::sys_time<std::chrono::milliseconds> moscowTime{
			std::chrono::milliseconds{moscowMs}};
		const std::chrono::sys_days calendarDay =
			std::chrono::floor<std::chrono::days>(moscowTime);
		const std::chrono::year_month_day calendar{calendarDay};
		const std::chrono::hh_mm_ss<std::chrono::milliseconds> timeOfDay{
			moscowTime - calendarDay};

		const int32 year = static_cast<int32>(calendar.year());
		const int32 month = static_cast<int32>(static_cast<uint32>(calendar.month()));
		const int32 day = static_cast<int32>(static_cast<uint32>(calendar.day()));
		const int32 hour = static_cast<int32>(timeOfDay.hours().count());
		const int32 minute = static_cast<int32>(timeOfDay.minutes().count());
		const int32 second = static_cast<int32>(timeOfDay.seconds().count());

		char buffer[32];
		std::snprintf(
			buffer,
			sizeof(buffer),
			"%04d-%02d-%02d %02d:%02d:%02d",
			year,
			month,
			day,
			hour,
			minute,
			second);
		return String(buffer);
	}

	String formatMoscowDate(int64 utcMs)
	{
		String result = formatMoscowDateTime(utcMs);
		if (result.size() >= 10)
		{
			result.resize(10);
		}
		return result;
	}
}
