/*! \file ConsoleInput.h
    Cross-platform interactive-console input primitives for Core apps.

    Special console capabilities belong in Core (single-subpackage rule:
    everything lands in Core/Ext), never in application code with raw
    POSIX headers. Two operations cover the CLI-agent needs:

      IsTty()            -- is stdin an interactive terminal?
      PollKey(timeout)   -- wait up to `timeout` ms for keyboard input;
                            detects ESC (cancel gesture) and collects
                            printable keystrokes typed during the wait so
                            they can be replayed after the task ends.

    POSIX builds on termios+poll; Windows builds on the console API
    (peek/read of CHAR_DATA records in window mode). Ctrl+C/interrupt
    handling stays where it always was: ReplSession's portable signal
    trap -- this class never installs handlers.
*/
#ifndef _Core_Ext_ConsoleInput_h_
#define _Core_Ext_ConsoleInput_h_

#include <Core/Core.h>

namespace Upp {

class ConsoleInput {
public:
	static bool IsTty();

	// Waits up to timeout_ms for keyboard activity on stdin. Returns true
	// if an ESC keypress arrived during the wait. Printable characters
	// typed meanwhile are appended to `typed` for later replay.
	static bool PollKey(int timeout_ms, String& typed);
};

}

#endif