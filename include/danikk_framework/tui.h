#pragma once

#include <danikk_framework/danikk_framework.h>
#include <cstddef>
#include <cstdint>

namespace danikk_framework
{
	// Цвета (ANSI foreground: 30-37, background: 40-47)
	namespace colors
	{
		constexpr uint16 BLACK = 0;
		constexpr uint16 RED = 1;
		constexpr uint16 GREEN = 2;
		constexpr uint16 YELLOW = 3;
		constexpr uint16 BLUE = 4;
		constexpr uint16 MAGENTA = 5;
		constexpr uint16 CYAN = 6;
		constexpr uint16 WHITE = 7;
	}

	// Ячейка терминала
	struct Cell
	{
		uint16 ch;
		uint16 fg;
		uint16 bg;
	};

	// Событие ввода
	enum class EventType : uint8
	{
		KEY,
		PRESS,
		RESIZE,
		MOUSE
	};

	struct Event
	{
		EventType type;
		uint16 key;
		int x;
		int y;
	};

	// Терминал — синглтон
	class Terminal
	{
	public:
		void init();
		void shutdown();

		void clear();
		void print(int x, int y, const char* text);
		void printCell(int x, int y, const Cell& cell);
		void printColored(int x, int y, const char* text, uint16 fg, uint16 bg);
		void present();

		Event pollEvent();
		int width() const;
		int height() const;

		friend Terminal& getTerminal();

	private:
		Cell* buffer_ = nullptr;
		int width_ = 0;
		int height_ = 0;
	};

	inline Terminal& getTerminal()
	{
		static Terminal instance;
		return instance;
	}

	#define TUI_INIT() danikk_framework::getTerminal().init()
	#define TUI_SHUTDOWN() danikk_framework::getTerminal().shutdown()
}
