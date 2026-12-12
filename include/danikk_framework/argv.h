#pragma once

#include <danikk_framework/danikk_framework.h>
#include <cstddef>

namespace danikk_framework
{
	class Argv
	{
	public:
		void init(int argc, char** argv);
		char* next();
		size_t remaining() const;
		void log();

		void checkInit();

		friend Argv& getArgv();

	private:
		size_t remaining_argv_ = 0;
		char** current_argv_ = nullptr;
	};

	Argv& getArgv();

	#define ARGV_INIT() danikk_framework::getArgv().init(argc, argv)
}
