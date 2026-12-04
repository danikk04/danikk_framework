#pragma once

#include <bit>
#include <cassert>
#include <type_traits>
#include <utility>

#include <danikk_framework/dynamic_array.h>

namespace danikk_framework
{
	/** @brief Dynamically grows indexed slots and tracks active slots with a uint64 bitset. */
	template<class value_t> class DynamicSparseArray
	{
		static_assert(std::is_default_constructible_v<value_t>,
			"DynamicSparseArray values must be default constructible");
		static_assert(std::is_move_constructible_v<value_t>,
			"DynamicSparseArray values must be move constructible");
		static_assert(std::is_move_assignable_v<value_t>,
			"DynamicSparseArray values must be move assignable");

		/** @brief Slot values indexed by stable sparse IDs; unoccupied slots hold default values. */
		DynamicArray<value_t> data;
		/** @brief Bit N marks slot N as occupied. */
		DynamicArray<uint64> occupied_data;

		static constexpr size_t bits_per_occupied_word = 64;

		static size_t getOccupiedWordCount(size_t slot_count)
		{
			return slot_count / bits_per_occupied_word
				+ (slot_count % bits_per_occupied_word == 0 ? 0 : 1);
		}

		void setOccupied(size_t index, bool occupied)
		{
			const size_t word_index = index / bits_per_occupied_word;
			const uint64 bit = uint64(1) << (index % bits_per_occupied_word);
			if(occupied)
			{
				occupied_data[word_index] |= bit;
			}
			else
			{
				occupied_data[word_index] &= ~bit;
			}
		}

		size_t findFreeSlot() const
		{
			for(size_t word_index = 0; word_index < occupied_data.size(); ++word_index)
			{
				const uint64 occupied_word = occupied_data[word_index];
				if(occupied_word == ~uint64(0))
				{
					continue;
				}
				for(size_t bit_index = 0; bit_index < bits_per_occupied_word; ++bit_index)
				{
					if((occupied_word & (uint64(1) << bit_index)) == 0)
					{
						const size_t slot_index = word_index * bits_per_occupied_word + bit_index;
						if(slot_index <= data.size())
						{
							return slot_index;
						}
					}
				}
			}
			return data.size();
		}

	public:
		static constexpr size_t invalid_index = static_cast<size_t>(-1);

		DynamicSparseArray() = default;
		DynamicSparseArray(const DynamicSparseArray&) = delete;
		DynamicSparseArray& operator=(const DynamicSparseArray&) = delete;
		DynamicSparseArray(DynamicSparseArray&&) = default;
		DynamicSparseArray& operator=(DynamicSparseArray&&) = default;

		/** @brief Number of occupied slots. */
		size_t size() const
		{
			size_t occupied_count = 0;
			for(const uint64 word : occupied_data)
			{
				uint64 remaining_bits = word;
				while(remaining_bits != 0)
				{
					remaining_bits &= remaining_bits - 1;
					occupied_count++;
				}
			}
			return occupied_count;
		}

		/** @brief Number of slots addressable by IDs, including unoccupied holes. */
		size_t slotCount() const
		{
			return data.size();
		}

		/** @brief Returns whether there are no occupied slots. */
		bool empty() const
		{
			for(const uint64 word : occupied_data)
			{
				if(word != 0)
				{
					return false;
				}
			}
			return true;
		}

		/** @brief Checks whether the given slot currently contains an active value. */
		bool isOccupied(size_t index) const
		{
			if(index >= data.size())
			{
				return false;
			}
			const size_t word_index = index / bits_per_occupied_word;
			const uint64 bit = uint64(1) << (index % bits_per_occupied_word);
			return (occupied_data[word_index] & bit) != 0;
		}

		/** @brief Returns the first occupied index at or after start, or invalid_index. */
		size_t findOccupiedFrom(size_t start) const
		{
			if(start >= data.size())
			{
				return invalid_index;
			}

			size_t word_index = start / bits_per_occupied_word;
			uint64 word = occupied_data[word_index] & (~uint64(0) << (start % bits_per_occupied_word));
			while(word == 0)
			{
				if(++word_index == occupied_data.size())
				{
					return invalid_index;
				}
				word = occupied_data[word_index];
			}
			return word_index * bits_per_occupied_word + std::countr_zero(word);
		}

		/** @brief Returns an active slot by ID, or null for an empty or invalid ID. */
		value_t* get(size_t index)
		{
			return isOccupied(index) ? &data[index] : nullptr;
		}

		const value_t* get(size_t index) const
		{
			return isOccupied(index) ? &data[index] : nullptr;
		}

		/** @brief Returns an active slot by ID; asserts if the slot is empty or invalid. */
		value_t& operator[](size_t index)
		{
			assert(isOccupied(index));
			return data[index];
		}

		const value_t& operator[](size_t index) const
		{
			assert(isOccupied(index));
			return data[index];
		}

		/** @brief Constructs a value in a specific free ID, returning null if it is occupied. */
		template<class... args_t> value_t* emplaceAt(size_t index, args_t&&... args)
		{
			if(index == invalid_index || isOccupied(index))
			{
				return nullptr;
			}
			if(index >= data.size())
			{
				data.resize(index + 1);
			}
			const size_t required_word_count = getOccupiedWordCount(data.size());
			if(occupied_data.size() < required_word_count)
			{
				occupied_data.resize(required_word_count, uint64(0));
			}
			data[index] = value_t(std::forward<args_t>(args)...);
			setOccupied(index, true);
			return &data[index];
		}

		/** @brief Constructs a value in the first free ID and returns that ID, or invalid_index. */
		template<class... args_t> size_t emplace(args_t&&... args)
		{
			const size_t index = findFreeSlot();
			return emplaceAt(index, std::forward<args_t>(args)...) == nullptr
				? invalid_index : index;
		}

		/** @brief Resets a slot to its default value and marks its ID free for reuse. */
		bool erase(size_t index)
		{
			if(!isOccupied(index))
			{
				return false;
			}
			data[index] = value_t();
			setOccupied(index, false);
			return true;
		}

		/** @brief Destroys all slot values and resets the slot range while retaining array capacity. */
		void clear()
		{
			data.clear();
			occupied_data.clear();
		}

		/** @brief Reserves storage for at least this many addressable slots without occupying them. */
		void reserveSlots(size_t slot_count)
		{
			data.reservesize(slot_count);
			occupied_data.reservesize(getOccupiedWordCount(slot_count));
		}

	};
}
