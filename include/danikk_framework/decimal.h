#pragma once

#include<danikk_framework/danikk_framework.h>
#include<danikk_framework/config.h>

#include <cmath>
#include <limits>
#include <cstdio>

namespace danikk_framework
{
	template <class value_type,int32 precision> class Decimal
	{
		static_assert(precision > 0);
	private:
		value_type value = 0;

	public:
		constexpr Decimal() = default;

		constexpr explicit Decimal(value_type raw)
			: value(raw)
		{}

		static constexpr Decimal fromRaw(value_type raw)
		{
			return Decimal(raw);
		}

		static constexpr Decimal fromInt(int32 integer)
		{
			return Decimal(integer * precision);
		}

		static constexpr Decimal fromDouble(double v)
		{
			return Decimal(static_cast<value_type>(std::round(v * precision)));
		}

		constexpr value_type raw() const
		{
			return value;
		}

		constexpr int32 toInt() const
		{
			return value / precision;
		}

		constexpr double toDouble() const
		{
			return static_cast<double>(value) / precision;
		}

		constexpr float toFloat() const
		{
			return static_cast<float>(toDouble());
		}

		constexpr value_type maxRaw() const
		{
			return std::numeric_limits<value_type>::max();
		}

		constexpr bool valid() const
		{
			return value >= 0 && value <= maxRaw();
		}

		constexpr Decimal abs() const
		{
			return Decimal(static_cast<value_type>(value < 0 ? -value : value));
		}

		constexpr Decimal operator+(Decimal other) const
		{
			return fromRaw(value + other.value);
		}

		constexpr Decimal operator-(Decimal other) const
		{
			return fromRaw(value - other.value);
		}

		constexpr Decimal operator*(int32_t multiplier) const
		{
			return fromRaw(value * multiplier);
		}

		constexpr Decimal operator/(int32_t divisor) const
		{
			return fromRaw(value / divisor);
		}

		constexpr Decimal& operator+=(Decimal other)
		{
			value += other.value;
			return *this;
		}

		constexpr Decimal& operator-=(Decimal other)
		{
			value -= other.value;
			return *this;
		}

		constexpr bool operator==(Decimal other) const
		{
			return value == other.value;
		}

		constexpr bool operator!=(Decimal other) const
		{
			return value != other.value;
		}

		constexpr bool operator<(Decimal other) const
		{
			return value < other.value;
		}

		constexpr bool operator>(Decimal other) const
		{
			return value > other.value;
		}

		constexpr bool operator<=(Decimal other) const
		{
			return value <= other.value;
		}

		constexpr bool operator>=(Decimal other) const
		{
			return value >= other.value;
		}
	};

	template <class value_type, int32 precision, class char_t, class traits_t>
	inline std::basic_ostream<char_t, traits_t>&
	operator<<(std::basic_ostream<char_t, traits_t>& out,
		   const Decimal<value_type, precision>& d)
	{
		const auto whole = d.value / precision;
		auto frac = static_cast<value_type>(std::abs(d.value % precision));
		const auto dec_digits = static_cast<int>(std::log10(static_cast<double>(precision)));
		char buf[64];
		std::snprintf(buf, sizeof(buf), "%lld.%0*d",
			      static_cast<long long>(whole), dec_digits,
			      static_cast<int>(frac));
		out << buf;
		return out;
	}
}
