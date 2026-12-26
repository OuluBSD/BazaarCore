/*! \file ConsoleInput.cpp
    Implementations of the two cross-platform console primitives declared
    in ConsoleInput.h. Platform branches use U++'s PLATFORM_* macros; no
    raw POSIX headers leak into consumers.
*/

#include "ConsoleInput.h"

#ifdef PLATFORM_WIN32
#include <windows.h>
#include <io.h>
#else
#include <termios.h>
#include <unistd.h>
#include <poll.h>
#include <errno.h>
#endif

namespace Upp {

bool ConsoleInput::IsTty()
{
#ifdef PLATFORM_WIN32
	return _isatty(_fileno(stdin)) != 0;
#else
	return isatty(STDIN_FILENO) != 0;
#endif
}

bool ConsoleInput::PollKey(int timeout_ms, String& typed)
{
#ifdef PLATFORM_WIN32
	// Window mode: keyboard records accumulate without echo or line
	// processing; we peek/wait on the input buffer and drain KEY_EVENTs.
	HANDLE hin = GetStdHandle(STD_INPUT_HANDLE);
	if(hin == INVALID_HANDLE_VALUE || hin == NULL)
		return false;
	DWORD saved = 0;
	if(!GetConsoleMode(hin, &saved))
		return false;
	SetConsoleMode(hin, ENABLE_WINDOW_INPUT);

	bool esc = false;
	const int slice = 10; // ms per wait slice so long timeouts stay responsive
	int waited = 0;
	while(waited < timeout_ms) {
		DWORD n = 0;
		if(!PeekConsoleInputA(hin, NULL, 0, &n) || n == 0) {
			Sleep(slice);
			waited += slice;
			continue;
		}
		Vector<INPUT_RECORD> recs(n + 1);
		DWORD got = 0;
		if(!ReadConsoleInputA(hin, &recs[0], n, &got))
			break;
		for(DWORD i = 0; i < got; i++) {
			if(recs[i].EventType != KEY_EVENT || !recs[i].Event.KeyEvent.bKeyDown)
				continue;
			WORD c = recs[i].Event.KeyEvent.wVirtualKeyCode;
			char ch = recs[i].Event.KeyEvent.uChar.AsciiChar;
			if(c == VK_ESCAPE && ch == 27) {
				esc = true;
				continue;
			}
			if(ch >= 32 && ch != 127)
				typed.Cat((char)ch);
		}
		break; // events drained; caller decides whether to keep waiting
	}
	SetConsoleMode(hin, saved);
	return esc;
#else
	// POSIX: raw-ish canonical read via poll; same contract as above.
	termios oldt;
	if(tcgetattr(STDIN_FILENO, &oldt) != 0)
		return false;
	termios raw = oldt;
	raw.c_lflag &= ~(ICANON | ECHO);
	tcsetattr(STDIN_FILENO, TCSANOW, &raw);

	bool esc = false;
	pollfd pfd;
	pfd.fd = STDIN_FILENO;
	pfd.events = POLLIN;
	pfd.revents = 0;
	int left = timeout_ms;
	while(left > 0) {
		int n = poll(&pfd, 1, left > 10 ? 10 : left);
		left -= 10;
		if(n == 0)
			continue;
		if(n < 0 && errno == EINTR)
			continue;
		if(n < 0)
			break;
		char c = 0;
		ssize_t r = read(STDIN_FILENO, &c, 1);
		if(r <= 0)
			break;
		if((unsigned char)c == 27)
			esc = true;
		else if((unsigned char)c >= 32 && c != 127)
			typed.Cat(c);
	}
	tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
	return esc;
#endif
}

}