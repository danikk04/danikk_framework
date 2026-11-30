#include <danikk_framework/thread.h>
#include <danikk_framework/dynamic_array.h>
#include <chrono>
#include <stdexcept>

namespace danikk_framework
{
	class TaskExecutor
	{
		std::mutex mutex;
		std::condition_variable task_available;
		DynamicArray<Task> queued_tasks;
		size_t next_task_index = 0;
		std::thread* workers = nullptr;
		size_t worker_count = 0;
		bool stopping = false;

		void runWorker();

	public:
		~TaskExecutor();
		void initialize(size_t worker_count);
		void submit(const Task& task);
		void shutdown();
	};

	TaskExecutor& getTaskExecutor()
	{
		static TaskExecutor executor;
		return executor;
	}

	Task::Task(std::function<void()> function)
		: state(std::make_shared<State>(static_cast<std::function<void()>&&>(function)))
	{
		if(!state->function) throw std::invalid_argument("Task callable must not be empty");
	}

	Task::Task(call_function_t call, void* arg)
	{
		if(call == nullptr) throw std::invalid_argument("Task callback must not be null");
		state = std::make_shared<State>([call, arg]
		{
			call(arg);
		});
	}

	bool Task::isEnd() const
	{
		if(!state) return true;
		std::lock_guard<std::mutex> guard(state->mutex);
		return state->completed;
	}

	void Task::waitFor() const
	{
		if(!state) return;
		std::unique_lock<std::mutex> lock(state->mutex);
		if(!state->submitted && !state->completed)
			throw std::logic_error("Cannot wait for a task that has not been submitted");
		state->completed_condition.wait(lock, [this] { return state->completed; });
		const std::exception_ptr exception = state->exception;
		lock.unlock();
		if(exception) std::rethrow_exception(exception);
	}

	void Task::execute() const noexcept
	{
		if(!state) return;
		std::function<void()> function;
		{
			std::lock_guard<std::mutex> guard(state->mutex);
			if(state->completed) return;
			function = static_cast<std::function<void()>&&>(state->function);
		}

		std::exception_ptr exception;
		try
		{
			function();
		}
		catch(...)
		{
			exception = std::current_exception();
		}
		{
			std::lock_guard<std::mutex> guard(state->mutex);
			state->exception = exception;
			state->completed = true;
		}
		state->completed_condition.notify_all();
	}

	void Task::run() const
	{
		getTaskExecutor().submit(*this);
	}

	TaskExecutor::~TaskExecutor()
	{
		shutdown();
	}

	void TaskExecutor::initialize(size_t worker_count)
	{
		if(worker_count == 0)
		{
			throw std::invalid_argument("Task pool requires at least one worker");
		}
		std::unique_lock<std::mutex> lock(mutex);
		if(queued_tasks.size() != 0)
		{
			throw std::logic_error("Cannot initialize the task pool with queued tasks");
		}
		if(workers != nullptr)
		{
			throw std::logic_error("Task pool is already initialized");
		}
		stopping = false;
		std::thread* new_workers = new std::thread[worker_count];
		size_t started_worker_count = 0;
		try
		{
			for(; started_worker_count < worker_count; ++started_worker_count)
			{
				new_workers[started_worker_count] = std::thread(&TaskExecutor::runWorker, this);
			}
		}
		catch(...)
		{
			stopping = true;
			lock.unlock();
			task_available.notify_all();
			for(size_t index = 0; index < started_worker_count; ++index)
			{
				if(new_workers[index].joinable())
				{
					new_workers[index].join();
				}
			}
			delete[] new_workers;
			lock.lock();
			stopping = false;
			throw;
		}
		workers = new_workers;
		this->worker_count = worker_count;
	}

	void TaskExecutor::submit(const Task& task)
	{
		if(!task.state)
		{
			throw std::invalid_argument("Cannot run an empty Task");
		}
		std::unique_lock<std::mutex> pool_lock(mutex);
		if(stopping)
		{
			throw std::logic_error("Cannot run a Task while the task pool is stopping");
		}
		if(workers == nullptr || worker_count == 0)
		{
			throw std::logic_error("Initialize the task pool before running a Task");
		}
		{
			std::lock_guard<std::mutex> task_lock(task.state->mutex);
			if(task.state->submitted || task.state->completed || !task.state->function)
			{
				throw std::logic_error("Task has already been run or completed");
			}
			task.state->submitted = true;
		}
		try
		{
			queued_tasks.push(task);
		}
		catch(...)
		{
			std::lock_guard<std::mutex> task_lock(task.state->mutex);
			task.state->submitted = false;
			throw;
		}
		pool_lock.unlock();
		task_available.notify_one();
	}

	void TaskExecutor::runWorker()
	{
		while(true)
		{
			Task task;
			{
				std::unique_lock<std::mutex> lock(mutex);
				task_available.wait(lock, [this] { return stopping || next_task_index < queued_tasks.size(); });
				if(stopping && next_task_index >= queued_tasks.size())
				{
					return;
				}
				task = queued_tasks[next_task_index++];
				if(next_task_index == queued_tasks.size())
				{
					queued_tasks.clear();
					next_task_index = 0;
				}
			}
			task.execute();
		}
	}

	void TaskExecutor::shutdown()
	{
		std::thread* workers_to_join = nullptr;
		size_t workers_to_join_count = 0;
		{
			std::lock_guard<std::mutex> guard(mutex);
			if(workers == nullptr)
			{
				return;
			}
			stopping = true;
			workers_to_join = workers;
			workers_to_join_count = worker_count;
		}
		task_available.notify_all();
		for(size_t index = 0; index < workers_to_join_count; ++index)
		{
			if(workers_to_join[index].joinable())
			{
				workers_to_join[index].join();
			}
		}
		delete[] workers_to_join;
		{
			std::lock_guard<std::mutex> guard(mutex);
			workers = nullptr;
			worker_count = 0;
			stopping = false;
			queued_tasks.clear();
			next_task_index = 0;
		}
	}

	void initializeTaskPool(size_t worker_count)
	{
		getTaskExecutor().initialize(worker_count);
	}

	void shutdownTaskPool()
	{
		getTaskExecutor().shutdown();
	}

	thread_local Thread* this_thread = NULL;

	void Thread::threadEnable(Thread& ref)
	{
		this_thread = &ref;
		pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
		pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, NULL);
	}

	Thread& Thread::thisThread()
	{
		return *this_thread;
	}

	bool Thread::started()
	{
		return joinable();
	}

	void Thread::join()
	{
		static_cast<thread*>(this)->join();
	}

	/*CycleThread::~CycleThread()
	{
		cancellation_request = true;
	}*/



	void Mutex::lock()
	{
		static_cast<std::mutex*>(this)->lock();
		m_locked = true;
	}

	void Mutex::unlock()
	{
		static_cast<std::mutex*>(this)->unlock();
		m_locked = false;
	}

	bool Mutex::locked()
	{
		return m_locked;
	}

	MutexUser::MutexUser(Mutex& ref)
	{
		ptr = &ref;
		ptr->lock();
	}

	MutexUser::~MutexUser()
	{
		if(ptr)
		{
			ptr->unlock();
		}
	}

	MutexUser::operator bool()
	{
		return (bool)ptr;
	}

	void sleep_for(uint32 ms)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(ms));
	}

	thread_local const char* thread_label = "";
	thread_local bool is_main_thread;
}
