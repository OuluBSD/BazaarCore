#ifndef _Core_Game_CardGameCompactPath_h_
#define _Core_Game_CardGameCompactPath_h_

// Diagnostic representation and helper routines for compact card game state paths
// (see docs/CardGame.md for full specification).

struct CardGamePathInfo {
	int            players    = 0;
	int            dealer     = -1;
	int            hero_seat  = -1;
	String         hero_name  = "";
	String         unit       = "$";
	int            big_blind  = 0;
	Vector<String> hole_cards;
	Vector<String> board_cards;
	String         stage      = "wait"; // wait | preflop | flop | turn | river | fold
	int            in_turn    = -1;
	int            pot        = 0;

	bool Parse(const String& compact_path);
};

#endif
