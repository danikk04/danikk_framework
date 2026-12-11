#pragma once

#include <danikk_framework/assert.h>
#include <danikk_framework/danikk_framework.h>

namespace danikk_framework
{
	/// @brief Compact array storing 2-bit values (0-3) packed into uint64 words.
	///
	/// Each element occupies exactly 2 bits, so 32 values fit into a single uint64.
	/// Useful for storing small enums, states, or flags with minimal memory footprint.
	template<size_t m_capacity>
	class ArrayUint2
	{
		static constexpr size_t values_per_word = 32;
		static constexpr size_t word_count = (m_capacity + values_per_word - 1) / values_per_word;
		uint64 words[word_count]{};

	public:
		/// Maximum number of elements this array can hold.
		static constexpr size_t capacity = m_capacity;

		/// Get the 2-bit value at the given index.
		/// @param index element index (must be < capacity)
		/// @return value in range [0, 3]
		uint8 get(size_t index) const
		{
			assert(index < capacity);
			const size_t word_index = index / values_per_word;
			const size_t shift = (index % values_per_word) * 2;
			return static_cast<uint8>((words[word_index] >> shift) & 3u);
		}

		/// Set the 2-bit value at the given index.
		/// @param index element index (must be < capacity)
		/// @param value value in range [0, 3]
		void set(size_t index, uint8 value)
		{
			assert(index < capacity);
			assert(value < 4);
			const size_t word_index = index / values_per_word;
			const size_t shift = (index % values_per_word) * 2;
			const uint64 value_mask = uint64(3) << shift;
			words[word_index] = (words[word_index] & ~value_mask)
				| (static_cast<uint64>(value) << shift);
		}

		/// Reset all elements to zero.
		void reset()
		{
			for(size_t word_index = 0; word_index < word_count; ++word_index)
			{
				words[word_index] = 0;
			}
		}
	};
}
