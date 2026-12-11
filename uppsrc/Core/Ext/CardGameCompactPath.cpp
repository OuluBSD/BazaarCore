#include "Game.h"

namespace Upp {

static int NextActiveSeat(int current, const Vector<bool>& active, int n)
{
	if(n <= 0) return 0;
	for(int step = 1; step <= n; step++) {
		int s = (current + step) % n;
		if(s < active.GetCount() && active[s])
			return s;
	}
	return (current + 1) % n;
}

bool CardGamePathInfo::Parse(const String& path_in)
{
	Vector<String> parts = Split(path_in, '/');
	if(parts.IsEmpty()) return false;

	board_cards.Clear();
	hole_cards.Clear();
	stage = "wait";
	pot = 0;

	int n = max(1, players);
	Vector<bool> active;
	active.SetCount(10, true);
	int turn = 0;

	// Pre-scan for table size, dealer, and hero seat
	for(const String& part : parts) {
		if(part.StartsWith("p")) {
			players = StrInt(part.Mid(1));
			n = max(1, players);
			active.SetCount(n, true);
		}
		else if(part.StartsWith("d")) {
			dealer = StrInt(part.Mid(1));
		}
		else if(part.StartsWith("H(")) {
			int colon1 = part.Find(':');
			if(colon1 >= 2) {
				String seat_part = part.Mid(2, colon1 - 2);
				if(seat_part.StartsWith("s")) {
					hero_seat = StrInt(seat_part.Mid(1));
				}
			}
		}
	}

	if(hero_seat < 0 && players > 0)
		hero_seat = players / 2;

	if(dealer >= 0) {
		if(players == 2)
			turn = dealer % 2;
		else
			turn = (dealer + 3) % n;
	}

	for(const String& part : parts) {
		if(part.StartsWith("u(")) {
			int open = part.Find('(');
			int close = part.Find(')', open);
			if(open >= 0 && close > open) {
				unit = part.Mid(open + 1, close - open - 1);
			}
		}
		else if(part.StartsWith("sb(")) {
			stage = "preflop";
			int open = part.Find('(');
			int close = part.Find(')', open);
			if(open >= 0 && close > open) {
				String sb_str = part.Mid(open + 1, close - open - 1);
				sb_str.Replace(unit, "");
				sb_str.Replace("$", "");
				pot += (int)ScanDouble(sb_str);
			}
		}
		else if(part.StartsWith("bb(")) {
			stage = "preflop";
			int open = part.Find('(');
			int close = part.Find(')', open);
			if(open >= 0 && close > open) {
				String bb_str = part.Mid(open + 1, close - open - 1);
				bb_str.Replace(unit, "");
				bb_str.Replace("$", "");
				big_blind = (int)ScanDouble(bb_str);
				pot += big_blind;
			}
		}
		else if(part.StartsWith("H(")) {
			pot = 0;
			int colon1 = part.Find(':');
			int colon2 = part.Find(':', colon1 + 1);
			int close = part.Find(')');
			if(colon1 >= 0 && colon2 > colon1) {
				hero_name = part.Mid(colon1 + 1, colon2 - colon1 - 1);
			}
			if(colon2 >= 0 && close > colon2) {
				String cards_str = part.Mid(colon2 + 1, close - colon2 - 1);
				if(cards_str != "??") {
					hole_cards.Clear();
					for(int i = 0; i + 1 < cards_str.GetCount(); i += 2) {
						String card;
						card.Cat(ToUpper(cards_str[i]));
						card.Cat(ToUpper(cards_str[i+1]));
						hole_cards.Add(card);
					}
				}
			}
		}
		else if(part.StartsWith("B(")) {
			int open = part.Find('(');
			int close = part.Find(')', open);
			if(open >= 0 && close > open) {
				String cards_str = part.Mid(open + 1, close - open - 1);
				for(int i = 0; i + 1 < cards_str.GetCount(); i += 2) {
					String card;
					card.Cat(ToUpper(cards_str[i]));
					card.Cat(ToUpper(cards_str[i+1]));
					board_cards.Add(card);
				}
				if(board_cards.GetCount() == 3) stage = "flop";
				else if(board_cards.GetCount() == 4) stage = "turn";
				else if(board_cards.GetCount() >= 5) stage = "river";

				turn = NextActiveSeat(dealer >= 0 ? dealer : 0, active, n);
			}
		}
		else {
			int actor_seat = turn;
			String act_token = part;
			int colon_idx = part.Find(':');
			if(part.StartsWith("s") && colon_idx > 1) {
				actor_seat = StrInt(part.Mid(1, colon_idx - 1));
				act_token = part.Mid(colon_idx + 1);
			}

			if(act_token.StartsWith("b(") || act_token.StartsWith("r(")) {
				int open = act_token.Find('(');
				int close = act_token.Find(')', open);
				if(open >= 0 && close > open) {
					String amt_str = act_token.Mid(open + 1, close - open - 1);
					amt_str.Replace(unit, "");
					amt_str.Replace("$", "");
					pot += (int)ScanDouble(amt_str);
				}
				turn = NextActiveSeat(actor_seat, active, n);
			}
			else if(act_token == "c" || act_token == "C" || act_token == "k" || act_token == "K") {
				turn = NextActiveSeat(actor_seat, active, n);
			}
			else if(act_token == "f" || act_token == "F") {
				if(actor_seat >= 0 && actor_seat < active.GetCount())
					active[actor_seat] = false;
				if(actor_seat == hero_seat)
					stage = "fold";
				turn = NextActiveSeat(actor_seat, active, n);
			}
		}
	}

	in_turn = (stage != "fold") ? turn : -1;
	return true;
}

} // namespace Upp
