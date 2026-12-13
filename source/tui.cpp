#include <danikk_framework/tui.h>
#include <danikk_framework/log.h>
#include <danikk_framework/cstring_functions.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <fcntl.h>

namespace danikk_framework
{
	namespace
	{
		struct termios old_termios_;
		bool termios_set = false;

		void setupTerminal()
		{
			if (termios_set) return;
			struct termios term;
			tcgetattr(STDIN_FILENO, &term);
			old_termios_ = term;
			term.c_lflag &= ~(ICANON | ECHO);
			term.c_cc[VMIN] = 0;
			term.c_cc[VTIME] = 0;
			tcsetattr(STDIN_FILENO, TCSANOW, &term);
			termios_set = true;
		}

		void restoreTerminal()
		{
			if (!termios_set) return;
			tcsetattr(STDIN_FILENO, TCSANOW, &old_termios_);
			termios_set = false;
		}

		int getWindowSize(int& width, int& height)
		{
			struct winsize ws;
			if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0)
			{
				width = ws.ws_col;
				height = ws.ws_row;
				return 0;
			}
			width = 80;
			height = 24;
			return -1;
		}
	}

	void Terminal::init()
	{
		setupTerminal();
		getWindowSize(width_, height_);
		buffer_ = new Cell[width_ * height_];
		clear();
		printf("\033[?25l"); // hide cursor
		printf("\033[2J");   // clear screen
		printf("\033[H");    // home cursor
		fflush(stdout);
	}

	void Terminal::shutdown()
	{
		delete[] buffer_;
		buffer_ = nullptr;
		printf("\033[?25h"); // show cursor
		restoreTerminal();
	}

	void Terminal::clear()
	{
		if (!buffer_) return;
		for (int i = 0; i < width_ * height_; i++)
		{
			buffer_[i].ch = 0;
			buffer_[i].fg = 0;
			buffer_[i].bg = 0;
		}
	}

	void Terminal::print(int x, int y, const char* text)
	{
		if (!buffer_ || !text) return;
		int len = static_cast<int>(std::strlen(text));
		for (int i = 0; i < len; i++)
		{
			int col = x + i;
			if (col < 0 || col >= width_) continue;
			int row = y;
			if (row < 0 || row >= height_) continue;
			buffer_[row * width_ + col].ch = static_cast<uint16>(text[i]);
		}
	}

	void Terminal::printCell(int x, int y, const Cell& cell)
	{
		if (!buffer_) return;
		if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
		buffer_[y * width_ + x] = cell;
	}

	void Terminal::printColored(int x, int y, const char* text, uint16 fg, uint16 bg)
	{
		if (!buffer_ || !text) return;
		int len = static_cast<int>(std::strlen(text));
		for (int i = 0; i < len; i++)
		{
			int col = x + i;
			if (col < 0 || col >= width_) continue;
			int row = y;
			if (row < 0 || row >= height_) continue;
			buffer_[row * width_ + col].ch = static_cast<uint16>(text[i]);
			buffer_[row * width_ + col].fg = fg;
			buffer_[row * width_ + col].bg = bg;
		}
	}

	void Terminal::present()
	{
		if (!buffer_) return;

		uint16 cur_fg = 0;
		uint16 cur_bg = 0;

		for (int row = 0; row < height_; row++)
		{
			printf("\033[%d;1H", row + 1);
			for (int col = 0; col < width_; col++)
			{
				const Cell& cell = buffer_[row * width_ + col];
				if (cell.ch == 0)
				{
					printf(" ");
				}
				else
				{
					if (cell.fg != cur_fg || cell.bg != cur_bg)
					{
						if (cell.fg == 0 && cell.bg == 0)
						{
							printf("\033[0m");
						}
						else
						{
							printf("\033[%d;%dm", cell.fg, cell.bg + 10);
						}
						cur_fg = cell.fg;
						cur_bg = cell.bg;
					}
					printf("%c", static_cast<char>(cell.ch));
				}
			}
			printf("\033[0m\033[K");
			cur_fg = 0;
			cur_bg = 0;
		}
		fflush(stdout);
	}

	Event Terminal::pollEvent()
	{
		Event event = { EventType::KEY, 0, 0, 0 };
		char buf[32];
		int n = read(STDIN_FILENO, buf, sizeof(buf) - 1);
		if (n > 0)
		{
			buf[n] = '\0';
			if (buf[0] == '\033')
			{
				if (n >= 3 && buf[1] == '[')
				{
					if (buf[2] == 'A') event.key = 259; // UP
					else if (buf[2] == 'B') event.key = 258; // DOWN
					else if (buf[2] == 'C') event.key = 261; // RIGHT
					else if (buf[2] == 'D') event.key = 260; // LEFT
					else if (buf[2] == '3') event.key = 262; // DELETE
					else if (buf[2] == 'Z') event.key = 258; // SHIFT+TAB
					else event.key = static_cast<uint16>(buf[2]);
				}
				else
				{
					event.key = static_cast<uint16>(buf[0]);
				}
			}
			else
			{
				event.key = static_cast<uint16>(buf[0]);
			}
		}
		else
		{
			event.key = 0;
		}
		return event;
	}

	int Terminal::width() const
	{
		return width_;
	}

	int Terminal::height() const
	{
		return height_;
	}
}
