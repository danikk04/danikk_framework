#pragma once

#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

#include <danikk_framework/array.h>
#include <danikk_framework/assert.h>
#include <danikk_framework/danikk_framework.h>

#define WAIT_FOR_MUTEX(MUTEX) MUTEX.lock(); MUTEX.unlock();
#define USE_MUTEX(MUTEX) if(danikk_framework::MutexUser __mu__ = danikk_framework::MutexUser(MUTEX))
#define THREAD_CANCELLATION_POINT if(isThreadCancellation()) { threadCancelAccept(); return; }

namespace danikk_framework
{
	extern thread_local const char* thread_label;
	extern thread_local bool is_main_thread;

	void initializeTaskPool(size_t worker_count);
	void shutdownTaskPool();

	class Thread : private std::thread
	{
	protected:
		static void threadEnable(Thread& ref);
	public:
		bool started();

		void join();

		Thread() = default;

		static Thread& thisThread();

		void checkCancellation();

		void isCancellationWait();

		template<typename call_t, typename... args_t> void start(call_t&& call, args_t&&... args)
		{
			threadEnable(*this);
			*reinterpret_cast<thread*>(this) = std::thread(call, args...);
		}
	};

	class Mutex : private std::mutex
	{
		bool64 m_locked = false;
	public:
		Mutex() = default;

		void lock();

		void unlock();

		bool locked();
	};

	class Task
	{
	private:
		struct State
		{
			mutable std::mutex mutex;
			std::condition_variable completed_condition;
			std::function<void()> function;
			std::exception_ptr exception;
			bool submitted = false;
			bool completed = true;

			State() = default;
			explicit State(std::function<void()> function)
				: function(static_cast<std::function<void()>&&>(function)), completed(false) {}
		};

		using call_function_t = void(*)(void*);
		std::shared_ptr<State> state;

		void execute() const noexcept;
		friend class TaskExecutor;

	public:
		/** @brief Creates an already-completed, empty task handle. */
		Task() = default;
		/** @brief Creates a task handle from an owned callable. */
		explicit Task(std::function<void()> function);
		/** @brief Adapts a C-style callback; the pointed argument must outlive the task. */
		Task(call_function_t call, void* arg);
		/** @brief Schedules this task on the framework-wide worker pool. */
		void run() const;
		/** @brief Returns whether execution has completed. */
		bool isEnd() const;
		/** @brief Waits for completion and rethrows any exception raised by the callable. */
		void waitFor() const;
	};

	class MutexUser
	{
	private:
		Mutex* ptr = NULL;
	public:
		MutexUser() = default;

		MutexUser(Mutex& ref);

		~MutexUser();

		operator bool();
	};

	void sleep_for(uint32 ms);
}
