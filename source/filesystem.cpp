#include <danikk_framework/filesystem.h>
#include <danikk_framework/cmd.h>
#include <danikk_framework/number.h>
#include <cstring>
#include <iostream>
#include <cstdlib>
#include <unistd.h>
#ifdef IS_WINDOWS
#include <windows.h>
#endif

using namespace std;

namespace danikk_framework
{
	static const char* systemTempDirectory = "/tmp/";

	static String tempDirectory;
	static String currentWorkingDirectory;
	static String desktopDirectory;
	static String executableDirectory;
	static bool desktopDirectoryInitialized = false;
	static bool executableDirectoryInitialized = false;

	const String& getcwd()
	{
		currentWorkingDirectory.resize(4096, '\0');
		if(::getcwd(currentWorkingDirectory.data(), currentWorkingDirectory.size()) == nullptr)
		{
			std::cerr << "getcwd failed" << std::endl;
			abort();
		}
		currentWorkingDirectory.resize(strlen(currentWorkingDirectory.c_string()));
		if(currentWorkingDirectory.empty() || currentWorkingDirectory.back() != '/')
		{
			currentWorkingDirectory += '/';
		}
		return currentWorkingDirectory;
	}

	const String& getDesktopDirectory()
	{
		if(!desktopDirectoryInitialized)
		{
			cmd::exec(desktopDirectory, "xdg-user-dir DESKTOP");
			while(!desktopDirectory.empty() && (desktopDirectory.back() == '\n' || desktopDirectory.back() == '\r'))
			{
				desktopDirectory.resize(desktopDirectory.size() - 1);
			}
			if(!desktopDirectory.empty() && desktopDirectory.back() != '/')
			{
				desktopDirectory += '/';
			}
			desktopDirectoryInitialized = true;
		}
		return desktopDirectory;
	}

	const String& getExecutableDirectory()
	{
		if(!executableDirectoryInitialized)
		{
			executableDirectory.resize(4096, '\0');
			const ssize_t path_size = readlink("/proc/self/exe", executableDirectory.data(), executableDirectory.size() - 1);
			if(path_size <= 0)
			{
				std::cerr << "/proc/self/exe readlink error" << std::endl;
				abort();
			}
			executableDirectory.resize(static_cast<size_t>(path_size));
			const size_t last_slash = executableDirectory.find_last_of('/');
			if(last_slash == String::npos)
			{
				std::cerr << "Executable path has no parent directory" << std::endl;
				abort();
			}
			executableDirectory.resize(last_slash + 1);
			executableDirectoryInitialized = true;
		}
		return executableDirectory;
	}

	String combinePath(const String& directory, const String& path)
	{
		String result = directory;
		if(!result.empty() && result.back() != '/' && result.back() != '\\')
		{
			result += pathSlash;
		}
		result += path;
		return result;
	}

	String getParentPath(const String& path)
	{
		const size_t slash = path.find_last_of("/\\");
		if(slash == String::npos)
		{
			return String();
		}
		if(slash == 0)
		{
			return path.substr(0, 1);
		}
		if(slash == 2 && path.size() > 2 && path[1] == ':')
		{
			return path.substr(0, 3);
		}
		return path.substr(0, slash);
	}

	bool resolvePath(const String& path, String& resolved_path)
	{
		static constexpr size_t resolved_path_capacity = 4096;
		resolved_path.resize(resolved_path_capacity, '\0');
#ifdef IS_LINUX
		if(realpath(path.c_string(), resolved_path.data()) == nullptr)
		{
			resolved_path.clear();
			return false;
		}
#elif IS_WINDOWS
		if(_fullpath(resolved_path.data(), path.c_string(), resolved_path_capacity) == nullptr)
		{
			resolved_path.clear();
			return false;
		}
#endif
		resolved_path.resize(strlen(resolved_path.c_string()));
		return true;
	}

	bool isSymbolicLink(const String& path)
	{
#ifdef IS_LINUX
		struct stat status{};
		return lstat(path.c_string(), &status) == 0 && S_ISLNK(status.st_mode);
#elif IS_WINDOWS
		const DWORD attributes = GetFileAttributesA(path.c_string());
		return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#endif
	}

	bool createDirectories(const String& path)
	{
		if(path.empty())
		{
			return true;
		}
		for(size_t index = 1; index <= path.size(); ++index)
		{
			if(index == path.size() || path[index] == '/' || path[index] == '\\')
			{
				String directory = path.substr(0, index);
				if(directory.empty() || directory == "." || directory == ".."
					|| directory.back() == '/' || directory.back() == '\\')
				{
					continue;
				}
				if(isDirectory(directory))
				{
					continue;
				}
#ifdef IS_LINUX
				if(mkdir(directory.c_string(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH) != 0
					&& (errno != EEXIST || !isDirectory(directory)))
				{
					return false;
				}
#elif IS_WINDOWS
				if(_mkdir(directory.c_string()) != 0 && (errno != EEXIST || !isDirectory(directory)))
				{
					return false;
				}
#endif
			}
		}
		return true;
	}

	const char* getTempDirectory()
	{
		return tempDirectory.c_string();
	}

	void getFullNameFromPath(const char* path, size_t size, String& result)
	{
		const char* end = path + size;
		const char* afterLastPathSlash = end;
		//Тут end переводим из '\0';
		end--;
		//Тут, если на конце стоит pathSlash, то end сдвигает.
		//Это нужно для директорий, так-как на конце может быть косая черта.
		if(*end == pathSlash)
		{
			end--;
		}
		while(*afterLastPathSlash != pathSlash)
		{
			afterLastPathSlash--;
		}
		result.copyData(afterLastPathSlash + 1, end);
	}

	void getFullNameFromPath(const char* path, String& result)
	{
		return getFullNameFromPath(path, strlen(path), result);
	}

	void getFullNameFromPath(const String& path, String& result)
	{
		return getFullNameFromPath(path.data(), path.size(), result);
	}

	static inline void getNameFromPathPtrs(const char* lastPointPtr, const char* lastPathSlashPtr, const char* end, String& result)
	{
		if(lastPathSlashPtr + 1 == end)
		{
			lastPathSlashPtr--;
			while(*lastPathSlashPtr != pathSlash)
			{
				--lastPathSlashPtr;
			}
		}

		if(lastPointPtr < lastPathSlashPtr)//если у файла нет расширения или у родительской директории есть расширение
		{
			result.copyData(lastPathSlashPtr + 1, end);
		}
		else
		{
			result.copyData(lastPathSlashPtr + 1, lastPointPtr - 1);
		}
	}

	void getNameFromPath(const char* path, String& result)
	{
		const char* lastPointPtr = NULL;
		const char* lastPathSlashPtr = NULL;
		const char* end = NULL;

		for(const char* current = path; true; current++)
		{
			char currentChar = *current;
			switch(currentChar)
			{
			case '.':
				lastPointPtr = current;
				break;
			case pathSlash:
				lastPathSlashPtr = current;
				break;
			case '\0':
				end = current;
				goto iter_end;
			}
		}
		iter_end:
		getNameFromPathPtrs(lastPointPtr, lastPathSlashPtr, end, result);
	}

	void getNameFromPath(const String& path, String& result)
	{
		const char* lastPointPtr = path.findLast('.');
		const char* lastPathSlashPtr = path.findLast(pathSlash);
		const char* end = path.data() + path.size();

		getNameFromPathPtrs(lastPointPtr, lastPathSlashPtr, end, result);
	}

	const char* getExtensionFromPath(const char* path)
	{
		const char* lastPathSlashPtr = strrchr(path, pathSlash);
		const char* lastPointPtr = strrchr(lastPathSlashPtr, '.');//Что-бы не итерироваться по path второй раз можно просто искать точку в lastPathSlashPtr.

		if(lastPointPtr == NULL)
		{
			return lastPathSlashPtr + 1;
		}
		else
		{
			if(lastPointPtr < lastPathSlashPtr)//Если у директории есть расширение.
			{
				return lastPathSlashPtr + 1;
			}
			else
			{
				return lastPointPtr + 1;
			}
		}
	}

	/*const char* generateTempPath()
	{
#ifdef IS_LINUX
		static StringBuffer<128> tempPath;

		static size_t counter = 0;

		while(true)
		{
			tempPath << tempDirectory.c_string() << numberToString(counter++);
			if(exits(tempPath.c_string()))
			{
				tempPath.clear();
			}
			else
			{
				break;
			}
		}
#else
#error not implemented
#endif
		return String((const char*)tempPath.data(), tempPath.size());
	}*/

	static void atexitTempDirectory()
	{
		remove(getTempDirectory());
	}

	void initTempDirectory(const char* name)
	{
		atexit(&atexitTempDirectory);

		//Тут создаётся папка для всех временных файлов приложения.
		//Если папки с названием приложения нет, то создаёт
		//её и использует.
		//Если она есть в конец добавляет номер.
		tempDirectory = systemTempDirectory;
		tempDirectory += name;
		tempDirectory += '/';
		if(exitsFile(tempDirectory))
		{
			String base_directory = tempDirectory;
			base_directory.resize(base_directory.size() - 1);
			size_t tempPathCounter = 0;
			while(true)
			{
				tempDirectory = base_directory;
				tempDirectory += '_';
				tempDirectory += numberToString(tempPathCounter++);
				tempDirectory += '/';
				if(!exitsFile(tempDirectory))
				{
					break;
				}
			}
		}
		createDirectory(tempDirectory);
	}

	void cwdToExd()
	{
		chdir(getExecutableDirectory().c_string());
	}
}
