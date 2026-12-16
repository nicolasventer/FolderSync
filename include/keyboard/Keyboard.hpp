#pragma once

#ifdef _WIN32
#include <conio.h>
#else
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

class Keyboard
{
public:
	Keyboard()
	{
#ifndef _WIN32
		tcgetattr(STDIN_FILENO, &oldt);
		termios newt = oldt;

		newt.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
		tcsetattr(STDIN_FILENO, TCSANOW, &newt);
#endif
	}
	Keyboard(const Keyboard&) = default;
	Keyboard(Keyboard&&) = delete;
	Keyboard& operator=(const Keyboard&) = default;
	Keyboard& operator=(Keyboard&&) = delete;
	~Keyboard()
	{
#ifndef _WIN32
		tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
	}

	bool keyPressed()
	{
#ifdef _WIN32
		return _kbhit();
#else
		fd_set set;
		FD_ZERO(&set);
		FD_SET(STDIN_FILENO, &set);

		timeval timeout{0, 0};

		return select(STDIN_FILENO + 1, &set, nullptr, nullptr, &timeout) > 0;
#endif
	}

	int getKey()
	{
#ifdef _WIN32
		return _getch();
#else
		unsigned char c;
		if (read(STDIN_FILENO, &c, 1) == 1) return c;
		return -1;
#endif
	}

private:
#ifndef _WIN32
	termios oldt{};
#endif
};
