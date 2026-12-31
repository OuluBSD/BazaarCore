#ifndef _Core_Game_CardGameProtocol_h_
#define _Core_Game_CardGameProtocol_h_

// Data structures and socket protocol for Server-Client Hero Action Suggestions
// (see docs/CardGame.md for full specification).

struct CardGameSuggestRequest {
	String protocol_version = "1.0";
	String msg_type         = "SUGGEST_REQUEST";
	String request_id;
	int    table_id         = 0;
	String compact_path;
	int    hero_seat        = -1;
	String hero_name;
	int    time_limit_ms    = 200;
	String solver_mode      = "gto";

	String ToJson() const;
	bool   FromJson(const String& json_str);
};

struct CardGameSuggestResponse {
	String protocol_version = "1.0";
	String msg_type         = "SUGGEST_RESPONSE";
	String request_id;
	int    table_id         = 0;
	String status           = "ok"; // "ok", "not_hero_turn", "invalid_path", "timeout", "error"

	// Primary suggestion details
	String primary_action   = "";   // "fold", "check", "call", "raise", "allin"
	double amount           = 0.0;
	String unit             = "$";
	String formatted        = "";   // e.g. "Call $4.00" or "Raise to $12.00"

	// Strategy distribution frequencies (0.0..1.0)
	double freq_fold        = 0.0;
	double freq_call        = 0.0;
	double freq_raise       = 0.0;

	double equity           = 0.0;  // Hero equity (0.0..1.0)
	int    latency_ms       = 0;

	String ToJson() const;
	bool   FromJson(const String& json_str);
};

// Protocol socket helper methods
bool SendJsonMessage(TcpSocket& socket, const String& json_payload);
bool ReadJsonMessage(TcpSocket& socket, String& json_payload, int timeout_ms = 3000);

#endif
