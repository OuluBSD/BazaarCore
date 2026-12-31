#include "Game.h"

namespace Upp {

String CardGameSuggestRequest::ToJson() const
{
	ValueMap m;
	m.Add("protocol_version", protocol_version);
	m.Add("msg_type", msg_type);
	m.Add("request_id", request_id);
	m.Add("table_id", table_id);
	m.Add("compact_path", compact_path);
	m.Add("hero_seat", hero_seat);
	m.Add("hero_name", hero_name);
	m.Add("time_limit_ms", time_limit_ms);
	m.Add("solver_mode", solver_mode);
	return AsJSON(m);
}

bool CardGameSuggestRequest::FromJson(const String& json_str)
{
	Value v = ParseJSON(json_str);
	if(v.IsNull() || !IsValueMap(v)) return false;

	protocol_version = v["protocol_version"].ToString();
	msg_type         = v["msg_type"].ToString();
	request_id       = v["request_id"].ToString();
	table_id         = (int)v["table_id"];
	compact_path     = v["compact_path"].ToString();
	hero_seat        = (int)v["hero_seat"];
	hero_name        = v["hero_name"].ToString();
	time_limit_ms    = (int)v["time_limit_ms"];
	solver_mode      = v["solver_mode"].ToString();
	return !compact_path.IsEmpty();
}

String CardGameSuggestResponse::ToJson() const
{
	ValueMap m;
	m.Add("protocol_version", protocol_version);
	m.Add("msg_type", msg_type);
	m.Add("request_id", request_id);
	m.Add("table_id", table_id);
	m.Add("status", status);

	ValueMap sug;
	sug.Add("primary_action", primary_action);
	sug.Add("amount", amount);
	sug.Add("unit", unit);
	sug.Add("formatted", formatted);
	m.Add("suggestion", sug);

	ValueMap strat;
	strat.Add("fold", freq_fold);
	strat.Add("call", freq_call);
	strat.Add("raise", freq_raise);
	m.Add("strategy_distribution", strat);

	m.Add("equity", equity);
	m.Add("latency_ms", latency_ms);
	return AsJSON(m);
}

bool CardGameSuggestResponse::FromJson(const String& json_str)
{
	Value v = ParseJSON(json_str);
	if(v.IsNull() || !IsValueMap(v)) return false;

	protocol_version = v["protocol_version"].ToString();
	msg_type         = v["msg_type"].ToString();
	request_id       = v["request_id"].ToString();
	table_id         = (int)v["table_id"];
	status           = v["status"].ToString();

	Value sug = v["suggestion"];
	if(!sug.IsNull() && IsValueMap(sug)) {
		primary_action = sug["primary_action"].ToString();
		amount         = (double)sug["amount"];
		unit           = sug["unit"].ToString();
		formatted      = sug["formatted"].ToString();
	}

	Value strat = v["strategy_distribution"];
	if(!strat.IsNull() && IsValueMap(strat)) {
		freq_fold = (double)strat["fold"];
		freq_call = (double)strat["call"];
		freq_raise = (double)strat["raise"];
	}

	equity     = (double)v["equity"];
	latency_ms = (int)v["latency_ms"];
	return true;
}

bool SendJsonMessage(TcpSocket& socket, const String& json_payload)
{
	String line = json_payload + "\n";
	int written = socket.Put(line.Begin(), line.GetCount());
	return written == line.GetCount();
}

bool ReadJsonMessage(TcpSocket& socket, String& json_payload, int timeout_ms)
{
	json_payload.Clear();
	int64 end_time = msecs() + timeout_ms;
	while(msecs() < end_time && socket.IsOpen()) {
		String line = socket.GetLine(100);
		if(!line.IsEmpty()) {
			json_payload = line;
			return true;
		}
		Sleep(5);
	}
	return false;
}

} // namespace Upp
