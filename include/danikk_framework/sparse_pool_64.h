#pragma once

#include <danikk_framework/danikk_framework.h>
#include <new>
#include <type_traits>
#include <utility>

namespace danikk_framework
{
	/** @brief Stores up to 64 non-movable objects in slots addressed by IDs 1 through 64. */
	template<class value_t> class SparsePool64
	{
		/** @brief Provides storage whose object lifetime is controlled by the occupancy mask. */
		union Slot
		{
			char unused;
			value_t value;

			Slot() : unused(0) {}
			~Slot() {}
		};

		Slot slots[64];
		/** @brief Bit N marks the object with external ID N + 1 as initialized. */
		uint64 occupied_mask = 0;

		static bool isValidId(uint32 id)
		{
			return id > 0 && id <= 64;
		}

		static uint64 getBit(uint32 id)
		{
			return uint64(1) << (id - 1);
		}

		static uint32 getSlotIndex(uint32 id)
		{
			return id - 1;
		}

		template<bool is_const> class IteratorBase
		{
			using pool_t = typename std::conditional<is_const, const SparsePool64, SparsePool64>::type;
			pool_t* pool = nullptr;
			uint64 remaining_mask = 0;

			friend class SparsePool64;

			IteratorBase(pool_t* pool, uint64 remaining_mask) : pool(pool), remaining_mask(remaining_mask) {}

		public:
			using value_type = value_t;
			using reference = typename std::conditional<is_const, const value_t&, value_t&>::type;
			using pointer = typename std::conditional<is_const, const value_t*, value_t*>::type;

			IteratorBase() = default;

			uint32 id() const
			{
				if(remaining_mask == 0) return 0;
				uint32 bit_index = 0;
				uint64 mask = remaining_mask;
				while((mask & 1) == 0)
				{
					mask >>= 1;
					++bit_index;
				}
				return bit_index + 1;
			}

			reference operator*() const
			{
				return *pool->get(id());
			}

			pointer operator->() const
			{
				return pool->get(id());
			}

			IteratorBase& operator++()
			{
				remaining_mask &= remaining_mask - 1;
				return *this;
			}

			bool operator==(const IteratorBase& other) const
			{
				return pool == other.pool && remaining_mask == other.remaining_mask;
			}

			bool operator!=(const IteratorBase& other) const
			{
				return !(*this == other);
			}
		};

	public:
		using iterator = IteratorBase<false>;
		using const_iterator = IteratorBase<true>;

		SparsePool64() = default;
		SparsePool64(const SparsePool64&) = delete;
		SparsePool64& operator=(const SparsePool64&) = delete;
		SparsePool64(SparsePool64&&) = delete;
		SparsePool64& operator=(SparsePool64&&) = delete;

		~SparsePool64()
		{
			clear();
		}

		/** @brief Constructs an object directly in its stable slot; ID zero is reserved as null. */
		template<class... args_t> value_t* emplace(uint32 id, args_t&&... args)
		{
			if(!isValidId(id)) return nullptr;
			const uint64 bit = getBit(id);
			if((occupied_mask & bit) != 0) return nullptr;
			value_t* value = new(&slots[getSlotIndex(id)].value) value_t(std::forward<args_t>(args)...);
			occupied_mask |= bit;
			return value;
		}

		/** @brief Returns the active object for an ID, or null when the ID is empty or invalid. */
		value_t* get(uint32 id)
		{
			if(!isValidId(id) || (occupied_mask & getBit(id)) == 0) return nullptr;
			return &slots[getSlotIndex(id)].value;
		}

		const value_t* get(uint32 id) const
		{
			if(!isValidId(id) || (occupied_mask & getBit(id)) == 0) return nullptr;
			return &slots[getSlotIndex(id)].value;
		}

		/** @brief Destroys one active object without moving any other slot. */
		bool erase(uint32 id)
		{
			value_t* value = get(id);
			if(value == nullptr) return false;
			value->~value_t();
			occupied_mask &= ~getBit(id);
			return true;
		}

		/** @brief Destroys every active object and leaves all slots empty. */
		void clear()
		{
			while(occupied_mask != 0)
			{
				uint32 bit_index = 0;
				uint64 mask = occupied_mask;
				while((mask & 1) == 0)
				{
					mask >>= 1;
					++bit_index;
				}
				erase(bit_index + 1);
			}
		}

		/** @brief Counts initialized objects by scanning the occupancy mask. */
		uint32 size() const
		{
			uint32 count = 0;
			uint64 mask = occupied_mask;
			while(mask != 0)
			{
				mask &= mask - 1;
				++count;
			}
			return count;
		}

		bool empty() const
		{
			return occupied_mask == 0;
		}

		/** @brief Starts ascending-ID iteration at the first occupied slot. */
		iterator begin()
		{
			return iterator(this, occupied_mask);
		}

		iterator end()
		{
			return iterator(this, 0);
		}

		const_iterator begin() const
		{
			return const_iterator(this, occupied_mask);
		}

		const_iterator end() const
		{
			return const_iterator(this, 0);
		}
	};
}
