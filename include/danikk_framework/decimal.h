#pragma once

#include <danikk_framework/danikk_framework.h>
#include <danikk_framework/number.h>
#include <danikk_framework/string.h>

#include <cmath>
#include <limits>
#include <type_traits>

namespace danikk_framework
{
	// Fixed-point decimal with fractional_digits digits after the point. The raw value is scaled by 10^fractional_digits.
	// The optional tag creates distinct semantic types with the same representation.
	template<class value_type, int32 fractional_digits, class tag = void> class Decimal
	{
		static_assert(std::is_integral_v<value_type>, "Decimal value_type must be integral");
		static_assert(fractional_digits >= 0, "Decimal fractional_digits must not be negative");
		static_assert(
			fractional_digits <= std::numeric_limits<value_type>::digits10,
			"Decimal fractional_digits exceed the value_type range");

		__extension__ typedef __int128 signed_wide_128;
		__extension__ typedef unsigned __int128 unsigned_wide_128;

		static constexpr value_type calculateScale()
		{
			value_type result = 1;
			for (int32 index = 0; index < fractional_digits; index++)
			{
				result *= static_cast<value_type>(10);
			}
			return result;
		}

	public:
		using raw_type = value_type;
		static constexpr int32 fractionalDigits = fractional_digits;
		static constexpr value_type scale = calculateScale();

		struct Format
		{
			// Number of fractional digits to render, clamped to the stored precision.
			int32 fractionalDigits = fractional_digits;
			bool trimTrailingZeros = false;
		};

	private:
		using signed_wide_type = std::conditional_t<
			(sizeof(value_type) >= 8),
			signed_wide_128,
			int64>;
		using unsigned_wide_type = std::conditional_t<
			(sizeof(value_type) >= 8),
			unsigned_wide_128,
			uint64>;
		using wide_type = std::conditional_t<
			std::is_signed_v<value_type>,
			signed_wide_type,
			unsigned_wide_type>;

		value_type value = 0;

		static constexpr wide_type absWide(wide_type value)
		{
			if constexpr (std::is_signed_v<value_type>)
			{
				if (value < 0)
				{
					return -value;
				}
			}
			return value;
		}

		static constexpr wide_type roundedDivide(wide_type numerator, wide_type denominator)
		{
			bool negative = false;
			if constexpr (std::is_signed_v<value_type>)
			{
				negative = (numerator < 0) != (denominator < 0);
			}

			const wide_type absoluteNumerator = absWide(numerator);
			const wide_type absoluteDenominator = absWide(denominator);
			wide_type quotient = absoluteNumerator / absoluteDenominator;
			const wide_type remainder = absoluteNumerator % absoluteDenominator;
			if (remainder * static_cast<wide_type>(2) >= absoluteDenominator)
			{
				quotient++;
			}

			if constexpr (std::is_signed_v<value_type>)
			{
				if (negative)
				{
					return -quotient;
				}
			}
			return quotient;
		}

		static constexpr bool fits(wide_type raw)
		{
			if constexpr (std::is_signed_v<value_type>)
			{
				return raw >= static_cast<wide_type>(std::numeric_limits<value_type>::lowest())
					&& raw <= static_cast<wide_type>(std::numeric_limits<value_type>::max());
			}
			else
			{
				return raw <= static_cast<wide_type>(std::numeric_limits<value_type>::max());
			}
		}

		static constexpr bool assignWide(wide_type raw, Decimal& result)
		{
			if (!fits(raw))
			{
				return false;
			}
			result = fromRaw(static_cast<value_type>(raw));
			return true;
		}

	public:
		constexpr Decimal() = default;

		constexpr explicit Decimal(value_type raw)
			: value(raw)
		{
		}

		static constexpr Decimal fromRaw(value_type raw)
		{
			return Decimal(raw);
		}

		static constexpr Decimal invalid()
		{
			return fromRaw(std::numeric_limits<value_type>::max());
		}

		static constexpr bool tryFromInt(value_type integer, Decimal& result)
		{
			const wide_type raw = static_cast<wide_type>(integer) * static_cast<wide_type>(scale);
			return assignWide(raw, result);
		}

		static constexpr Decimal fromInt(value_type integer)
		{
			Decimal result;
			if (!tryFromInt(integer, result))
			{
				return invalid();
			}
			return result;
		}

		static Decimal fromDouble(double input)
		{
			const long double scaled = static_cast<long double>(input)
				* static_cast<long double>(scale);
			if (!std::isfinite(scaled))
			{
				return invalid();
			}

			const long double rounded = std::round(scaled);
			const long double minimum = static_cast<long double>(
				std::numeric_limits<value_type>::lowest());
			const long double maximum = static_cast<long double>(
				std::numeric_limits<value_type>::max());
			if (rounded < minimum || rounded > maximum)
			{
				return invalid();
			}
			return fromRaw(static_cast<value_type>(rounded));
		}

		constexpr value_type raw() const
		{
			return value;
		}

		constexpr value_type toInt() const
		{
			return value / scale;
		}

		constexpr double toDouble() const
		{
			return static_cast<double>(value) / static_cast<double>(scale);
		}

		constexpr float toFloat() const
		{
			return static_cast<float>(toDouble());
		}

		static constexpr value_type maxRaw()
		{
			return std::numeric_limits<value_type>::max();
		}

		constexpr bool isInvalid() const
		{
			return value == maxRaw();
		}

		constexpr bool isValid() const
		{
			return !isInvalid();
		}

		constexpr bool valid() const
		{
			return isValid();
		}

		constexpr bool isZero() const
		{
			return value == 0;
		}

		constexpr bool isNegative() const
		{
			if constexpr (std::is_signed_v<value_type>)
			{
				return value < 0;
			}
			return false;
		}

		constexpr bool isPositive() const
		{
			if constexpr (std::is_signed_v<value_type>)
			{
				return value > 0;
			}
			return value != 0;
		}

		constexpr Decimal abs() const
		{
			const wide_type magnitude = absWide(static_cast<wide_type>(value));
			if (!fits(magnitude))
			{
				return invalid();
			}
			return fromRaw(static_cast<value_type>(magnitude));
		}

		constexpr bool tryAdd(const Decimal& other, Decimal& result) const
		{
			const wide_type sum = static_cast<wide_type>(value)
				+ static_cast<wide_type>(other.value);
			return assignWide(sum, result);
		}

		constexpr bool trySubtract(const Decimal& other, Decimal& result) const
		{
			const wide_type difference = static_cast<wide_type>(value)
				- static_cast<wide_type>(other.value);
			return assignWide(difference, result);
		}

		constexpr bool tryMultiply(const Decimal& other, Decimal& result) const
		{
			const wide_type numerator = static_cast<wide_type>(value)
				* static_cast<wide_type>(other.value);
			const wide_type rounded = roundedDivide(
				numerator,
				static_cast<wide_type>(scale));
			return assignWide(rounded, result);
		}

		constexpr bool tryMultiplyInteger(value_type multiplier, Decimal& result) const
		{
			const wide_type scaled = static_cast<wide_type>(value)
				* static_cast<wide_type>(multiplier);
			return assignWide(scaled, result);
		}

		constexpr bool tryDivide(const Decimal& other, Decimal& result) const
		{
			if (other.value == 0)
			{
				return false;
			}

			const wide_type numerator = static_cast<wide_type>(value)
				* static_cast<wide_type>(scale);
			const wide_type rounded = roundedDivide(
				numerator,
				static_cast<wide_type>(other.value));
			return assignWide(rounded, result);
		}

		constexpr bool tryDivideInteger(value_type divisor, Decimal& result) const
		{
			if (divisor == 0)
			{
				return false;
			}

			const wide_type rounded = roundedDivide(
				static_cast<wide_type>(value),
				static_cast<wide_type>(divisor));
			return assignWide(rounded, result);
		}

		template<class percentage_value_type, int32 percentage_fractional_digits, class percentage_tag>
		static constexpr bool tryPercentageOf(
			const Decimal<percentage_value_type, percentage_fractional_digits, percentage_tag>& percentage,
			const Decimal& value,
			Decimal& result)
		{
			// Computes percentage percent of value, for example 105.5% of 1000.00.
			using percentage_type = Decimal<
				percentage_value_type,
				percentage_fractional_digits,
				percentage_tag>;
			const wide_type numerator = static_cast<wide_type>(percentage.raw())
				* static_cast<wide_type>(value.raw());
			const wide_type denominator = static_cast<wide_type>(percentage_type::scale)
				* static_cast<wide_type>(100);
			const wide_type rounded = roundedDivide(numerator, denominator);
			return assignWide(rounded, result);
		}

		constexpr Decimal operator+(Decimal other) const
		{
			Decimal result;
			if (!tryAdd(other, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal operator-(Decimal other) const
		{
			Decimal result;
			if (!trySubtract(other, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal operator*(const Decimal& other) const
		{
			Decimal result;
			if (!tryMultiply(other, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal operator*(value_type multiplier) const
		{
			Decimal result;
			if (!tryMultiplyInteger(multiplier, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal operator/(const Decimal& other) const
		{
			Decimal result;
			if (!tryDivide(other, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal operator/(value_type divisor) const
		{
			Decimal result;
			if (!tryDivideInteger(divisor, result))
			{
				return invalid();
			}
			return result;
		}

		constexpr Decimal& operator+=(const Decimal& other)
		{
			Decimal result;
			if (!tryAdd(other, result))
			{
				*this = invalid();
			}
			else
			{
				*this = result;
			}
			return *this;
		}

		constexpr Decimal& operator-=(const Decimal& other)
		{
			Decimal result;
			if (!trySubtract(other, result))
			{
				*this = invalid();
			}
			else
			{
				*this = result;
			}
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

		static bool parse(const String& text, Decimal& result)
		{
			index_t begin = 0;
			index_t end = text.size();

			while (begin < end && (text[begin] == ' ' || text[begin] == '\t'))
			{
				begin++;
			}
			while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t'))
			{
				end--;
			}

			if (begin == end)
			{
				return false;
			}

			bool negative = false;
			if (text[begin] == '+' || text[begin] == '-')
			{
				negative = text[begin] == '-';
				begin++;
			}
			if (negative && !std::is_signed_v<value_type>)
			{
				return false;
			}

			const unsigned_wide_type positiveLimit = static_cast<unsigned_wide_type>(
				std::numeric_limits<value_type>::max());
			const unsigned_wide_type limit = negative
				? positiveLimit + 1
				: positiveLimit;
			const unsigned_wide_type unsignedScale = static_cast<unsigned_wide_type>(scale);
			const unsigned_wide_type maximumWhole = limit / unsignedScale;

			unsigned_wide_type whole = 0;
			bool hasWholeDigits = false;
			while (begin < end && text[begin] >= '0' && text[begin] <= '9')
			{
				const unsigned_wide_type digit = static_cast<unsigned_wide_type>(text[begin] - '0');
				const unsigned_wide_type nextWhole = whole * 10 + digit;
				if (nextWhole > maximumWhole)
				{
					return false;
				}
				whole = nextWhole;
				hasWholeDigits = true;
				begin++;
			}

			unsigned_wide_type fraction = 0;
			int32 parsedFractionDigits = 0;
			if (begin < end && text[begin] == '.')
			{
				begin++;
				while (begin < end && text[begin] >= '0' && text[begin] <= '9')
				{
					if (parsedFractionDigits >= fractional_digits)
					{
						return false;
					}
					fraction = fraction * 10 + static_cast<unsigned_wide_type>(text[begin] - '0');
					parsedFractionDigits++;
					begin++;
				}

				if (parsedFractionDigits == 0)
				{
					return false;
				}
			}

			if (!hasWholeDigits || begin != end)
			{
				return false;
			}

			while (parsedFractionDigits < fractional_digits)
			{
				fraction *= 10;
				parsedFractionDigits++;
			}

			const unsigned_wide_type scaledWhole = whole * unsignedScale;
			if (fraction > limit - scaledWhole)
			{
				return false;
			}

			const unsigned_wide_type magnitude = scaledWhole + fraction;
			if (negative)
			{
				if (magnitude == positiveLimit + 1)
				{
					result = fromRaw(std::numeric_limits<value_type>::lowest());
				}
				else
				{
					result = fromRaw(-static_cast<value_type>(magnitude));
				}
			}
			else
			{
				result = fromRaw(static_cast<value_type>(magnitude));
			}
			return true;
		}

		String toString(const Format& format = {}) const
		{
			int32 outputFractionalDigits = format.fractionalDigits;
			if (outputFractionalDigits < 0)
			{
				outputFractionalDigits = 0;
			}
			else if (outputFractionalDigits > fractional_digits)
			{
				outputFractionalDigits = fractional_digits;
			}

			const wide_type rawValue = static_cast<wide_type>(value);
			const bool rawNegative = isNegative();
			const unsigned_wide_type magnitude = rawNegative
				? static_cast<unsigned_wide_type>(-rawValue)
				: static_cast<unsigned_wide_type>(rawValue);

			const unsigned_wide_type sourceScale =
				static_cast<unsigned_wide_type>(scale);
			unsigned_wide_type outputScale = 1;
			for (int32 index = 0; index < outputFractionalDigits; index++)
			{
				outputScale *= 10;
			}

			const unsigned_wide_type dropScale = sourceScale / outputScale;
			const unsigned_wide_type roundedMagnitude =
				(magnitude + dropScale / 2) / dropScale;
			const bool negative = rawNegative && roundedMagnitude != 0;
			const unsigned_wide_type whole = roundedMagnitude / outputScale;
			unsigned_wide_type fraction = roundedMagnitude % outputScale;

			String result;
			if (negative)
			{
				result += '-';
			}

			result += numberToString(static_cast<uint64>(whole));
			if (outputFractionalDigits == 0)
			{
				return result;
			}

			char fractionText[fractional_digits > 0 ? fractional_digits : 1];
			unsigned_wide_type divisor = outputScale / 10;
			for (int32 index = 0; index < outputFractionalDigits; index++)
			{
				const uint64 digit = static_cast<uint64>(fraction / divisor);
				fractionText[index] = static_cast<char>('0' + digit);
				fraction %= divisor;
				divisor /= 10;
			}

			int32 visibleFractionalDigits = outputFractionalDigits;
			if (format.trimTrailingZeros)
			{
				while (visibleFractionalDigits > 0
					&& fractionText[visibleFractionalDigits - 1] == '0')
				{
					visibleFractionalDigits--;
				}
			}

			if (visibleFractionalDigits > 0)
			{
				result += '.';
				result.appendData(fractionText, visibleFractionalDigits);
			}
			return result;
		}
	};

	template<class value_type, int32 fractional_digits, class tag, class char_t, class traits_t>
	inline std::basic_ostream<char_t, traits_t>& operator<<(
		std::basic_ostream<char_t, traits_t>& out,
		const Decimal<value_type, fractional_digits, tag>& value)
	{
		const String text = value.toString();
		out.write(text.data(), static_cast<std::streamsize>(text.size()));
		return out;
	}

	template<class stream_t, class value_type, int32 fractional_digits, class tag>
	requires requires(stream_t& out, const char* data, size_t size)
	{
		out.appendData(data, size);
	}
	inline stream_t& operator<<(
		stream_t& out,
		const Decimal<value_type, fractional_digits, tag>& value)
	{
		const String text = value.toString();
		out.appendData(text.data(), text.size());
		return out;
	}
}
