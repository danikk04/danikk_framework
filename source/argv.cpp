#include <danikk_framework/argv.h>
#include <danikk_framework/log.h>
#include <danikk_framework/cstring_functions.h>
#include <danikk_framework/thread.h>

namespace danikk_framework
{
	Argv& getArgv()
	{
		static Argv instance;
		return instance;
	}

	void Argv::init(int argc, char** argv)
	{
		thread_label = "MAIN";
		remaining_argv_ = argc - 1;
		current_argv_ = argv + 1;
	}

	void Argv::checkInit()
	{
		if (remaining_argv_ == 0)
		{
			logFatal("Call danikk_framework::argv::init.");
			abort();
		}
	}

	char* Argv::next()
	{
		checkInit();
		char* result = *current_argv_;
		remaining_argv_--;
		current_argv_++;
		return result;
	}

	size_t Argv::remaining() const
	{
		return remaining_argv_;
	}

	void Argv::log()
	{
		char** cur = current_argv_;
		char** end = current_argv_ + remaining_argv_;
		if (!startLogInfo())
		{
			return;
		}
		while (cur < end)
		{
			log_buffer << *cur << ' ';
			cur++;
		}
		endLog();
	}
}
