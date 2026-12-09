/* slippi_online/so_yg_msg.c
 * YouGame messages (see so_yg_msg.h). No networking.
 */
#include "so_yg_msg.h"
#include "so_util.h"
#include "string.h"

void so_yg_probe_build(u8 out[SO_YG_PROBE_LEN], u8 type, u64 token, u8 from_port)
{
	int i;
	out[0] = 'Y';
	out[1] = 'G';
	out[2] = 'P';
	out[3] = '2';
	out[4] = type;
	/* Melee Unlocked memcpy()s the uint64 on x86: little-endian bytes. */
	for (i = 0; i < 8; i++)
		out[5 + i] = (u8)(token >> (8 * i));
	out[13] = from_port;
}

int so_yg_probe_parse(const u8 *data, u32 len, u8 *type, u64 *token, u8 *player)
{
	u64 t = 0;
	int i;
	/* yougame_udp.h probe(): exactly 14 bytes, type 0-1, players 1-6 */
	if (len != SO_YG_PROBE_LEN || memcmp(data, "YGP2", 4) != 0 || data[4] > 1 || data[13] < 1 || data[13] > 6)
		return -1;
	for (i = 0; i < 8; i++)
		t |= (u64)data[5 + i] << (8 * i);
	*type = data[4];
	*token = t;
	*player = data[13];
	return 0;
}

void so_yg_hex64(u64 v, char out[17])
{
	static const char hex[] = "0123456789abcdef";
	int i;
	for (i = 15; i >= 0; i--) {
		out[i] = hex[v & 15];
		v >>= 4;
	}
	out[16] = '\0';
}

u64 so_yg_parse_hex64(const char *text)
{
	u64 v = 0;
	int n = 0;
	for (; *text; text++, n++) {
		char c = *text;
		int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
		if (d < 0 || n >= 16)
			return 0;
		v = (v << 4) | (u64)d;
	}
	return v;
}

static int b64url_value(char c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 26;
	if (c >= '0' && c <= '9')
		return c - '0' + 52;
	if (c == '-')
		return 62;
	if (c == '_')
		return 63;
	return -1;
}

int so_yg_ticket_path(const char *ticket, char *room, int room_size)
{
	static char payload[1024];
	const char *dot = strchr(ticket, '.');
	u32 bits = 0;
	int count = 0, n = 0;
	const char *p;
	SoJson doc, v;
	room[0] = '\0';
	/* rooms.cpp ticketInfo: one dot, base64url both sides */
	if (!dot || dot == ticket || !dot[1] || strchr(dot + 1, '.'))
		return -1;
	for (p = ticket; p < dot; p++) {
		int d = b64url_value(*p);
		if (d < 0)
			return -1;
		bits = (bits << 6) | (u32)d;
		count += 6;
		if (count >= 8) {
			count -= 8;
			if (n >= (int)sizeof(payload) - 1)
				return -1;
			payload[n++] = (char)((bits >> count) & 255);
		}
	}
	payload[n] = '\0';
	if (so_json_parse(&doc, payload, (u32)n) < 0 || so_json_type(&doc) != SO_JSON_OBJECT)
		return -1;
	if (so_json_get(&doc, "p", &v) < 0 || so_json_get(&doc, "g", &v) < 0 || so_json_get(&doc, "exp", &v) < 0)
		return -1;
	if (so_json_get(&doc, "c", &v) == 0 && so_json_string(&v, room, room_size) >= 0 && room[0])
		return 1;
	room[0] = '\0';
	return 0;
}

int so_yg_ticket_body(char *out, int size, const char *slug, const char *build, const char *player_id,
	const char *name, const char *version, const char *compat, const char *room, const char *direct)
{
	SoJsonWriter w;
	so_jw_init(&w, out, size);
	so_jw_object_begin(&w);
	/* host.cpp ticket(): the page's own request for a native game */
	so_jw_key(&w, "slug");
	so_jw_string(&w, slug);
	so_jw_key(&w, "native_build");
	so_jw_string(&w, build);
	so_jw_key(&w, "player_id");
	so_jw_string(&w, player_id);
	so_jw_key(&w, "name");
	so_jw_string(&w, name && name[0] ? name : "Player");
	so_jw_key(&w, "anonymous");
	so_jw_bool(&w, 0);
	so_jw_key(&w, "queue");
	so_jw_string(&w, room && room[0] ? "private" : "casual");
	/* this copy has no YouGame links: the match plays over own UDP */
	so_jw_key(&w, "links_flag");
	so_jw_long(&w, 1);
	so_jw_key(&w, "players");
	so_jw_long(&w, 2);
	so_jw_key(&w, "mode");
	so_jw_string(&w, "singles");
	so_jw_key(&w, "lobby");
	so_jw_object_begin(&w);
	so_jw_key(&w, "version");
	so_jw_long(&w, 1);
	so_jw_key(&w, "minPlayers");
	so_jw_long(&w, 2);
	so_jw_key(&w, "maxLocalPlayers");
	so_jw_long(&w, 1);
	so_jw_key(&w, "compatibility");
	so_jw_string(&w, compat);
	so_jw_object_end(&w);
	if (direct && direct[0]) {
		so_jw_key(&w, "direct");
		so_jw_string(&w, direct);
	}
	if (room && room[0]) {
		so_jw_key(&w, "room");
		so_jw_string(&w, room);
	}
	if (version && version[0]) {
		so_jw_key(&w, "copy_version");
		so_jw_string(&w, version);
	}
	so_jw_object_end(&w);
	return so_jw_finish(&w);
}

int so_yg_cand_msg(char *out, int size, const char *to, const char *compat, const char *code, const char *match,
	const char *lan, const char *ext, u64 token)
{
	SoJsonWriter w;
	char hex[17];
	so_yg_hex64(token, hex);
	so_jw_init(&w, out, size);
	so_jw_object_begin(&w);
	so_jw_key(&w, "t");
	so_jw_string(&w, "msg");
	so_jw_key(&w, "to");
	so_jw_string(&w, to);
	so_jw_key(&w, "d");
	so_jw_object_begin(&w);
	/* transport::candidate(direct=false, ...) plus links:false */
	so_jw_key(&w, "kind");
	so_jw_string(&w, "mu-cand");
	so_jw_key(&w, "v");
	so_jw_long(&w, 2);
	so_jw_key(&w, "compat");
	so_jw_string(&w, compat);
	so_jw_key(&w, "code");
	so_jw_string(&w, code ? code : "");
	so_jw_key(&w, "match");
	so_jw_string(&w, match ? match : "");
	so_jw_key(&w, "lan");
	so_jw_string(&w, lan ? lan : "");
	so_jw_key(&w, "ext");
	so_jw_string(&w, ext ? ext : "");
	so_jw_key(&w, "token");
	so_jw_string(&w, hex);
	so_jw_key(&w, "links");
	so_jw_bool(&w, 0);
	so_jw_object_end(&w);
	so_jw_object_end(&w);
	return so_jw_finish(&w);
}

int so_yg_roster(const SoJson *frame, SoYgSeat *seats, int max, char *me, int me_size)
{
	SoJson list, item;
	int i, n, count = 0;
	char t[16];
	so_json_get_string(frame, "t", t, sizeof(t), "");
	if (me && strcmp(t, "welcome") == 0)
		so_json_get_string(frame, "me", me, me_size, "");
	if (so_json_get(frame, "participants", &list) < 0 && so_json_get(frame, "players", &list) < 0)
		return -1;
	if (so_json_type(&list) != SO_JSON_ARRAY)
		return -1;
	n = so_json_count(&list);
	for (i = 0; i < n && count < max; i++) {
		SoYgSeat *s = &seats[count];
		if (so_json_at(&list, i, &item) < 0 || so_json_type(&item) != SO_JSON_OBJECT)
			continue;
		if (so_json_get_long(&item, "localIndex", 0) != 0)
			continue;
		so_json_get_string(&item, "id", s->id, sizeof(s->id), "");
		so_json_get_string(&item, "connectionId", s->conn, sizeof(s->conn), "");
		so_json_get_string(&item, "name", s->name, sizeof(s->name), "Player");
		s->slot = (int)so_json_get_long(&item, "slot", -1);
		if (!s->conn[0] || s->slot < 0 || s->slot >= SO_YG_MAX_SEATS)
			continue;
		count++;
	}
	return count;
}

int so_yg_cand_parse(const SoJson *frame, const char *compat, SoYgCand *out, char *error, int error_size)
{
	SoJson d;
	char t[8], kind[16], text[64], token[24];
	so_json_get_string(frame, "t", t, sizeof(t), "");
	if (strcmp(t, "msg") != 0 || so_json_get(frame, "d", &d) < 0 || so_json_type(&d) != SO_JSON_OBJECT)
		return 0;
	so_json_get_string(&d, "kind", kind, sizeof(kind), "");
	if (strcmp(kind, "mu-cand") != 0 || so_json_get_long(&d, "v", 0) != 2)
		return 0;
	memset(out, 0, sizeof(*out));
	so_json_get_string(frame, "from", out->from, sizeof(out->from), "");
	so_json_get_string(&d, "compat", text, sizeof(text), "");
	if (strcmp(text, compat) != 0) {
		/* yougame_link.cpp's words for this */
		strlcpy(error, "Your opponent is on a different Melee Unlocked version or mod build", error_size);
		return -1;
	}
	so_json_get_string(&d, "token", token, sizeof(token), "");
	out->token = so_yg_parse_hex64(token);
	if (!out->token) {
		strlcpy(error, "This opponent's game can only connect through the YouGame app", error_size);
		return -1;
	}
	so_json_get_string(&d, "code", out->code, sizeof(out->code), "");
	so_json_get_string(&d, "match", out->match, sizeof(out->match), "");
	so_json_get_string(&d, "slippi", out->slippi, sizeof(out->slippi), "");
	so_json_get_string(&d, "lan", text, sizeof(text), "");
	if (text[0] && so_parse_endpoint(text, &out->lan_addr, &out->lan_port) < 0)
		out->lan_addr = 0, out->lan_port = 0;
	so_json_get_string(&d, "ext", text, sizeof(text), "");
	if (text[0] && so_parse_endpoint(text, &out->ext_addr, &out->ext_port) < 0)
		out->ext_addr = 0, out->ext_port = 0;
	if (!out->from[0] || (!out->lan_addr && !out->ext_addr)) {
		strlcpy(error, "Your opponent sent no address", error_size);
		return -1;
	}
	return 1;
}

int so_yg_link_report(char *out, int size, int ok, const char *via, u32 ms)
{
	SoJsonWriter w;
	so_jw_init(&w, out, size);
	so_jw_object_begin(&w);
	so_jw_key(&w, "t");
	so_jw_string(&w, "linkReport");
	so_jw_key(&w, "ok");
	so_jw_bool(&w, ok);
	so_jw_key(&w, "via");
	so_jw_string(&w, via);
	so_jw_key(&w, "ms");
	so_jw_long(&w, (long)ms);
	so_jw_key(&w, "transport");
	so_jw_string(&w, "own");
	so_jw_object_end(&w);
	return so_jw_finish(&w);
}

int so_yg_device_code_parse(const char *text, u32 len, SoYgDeviceCode *out)
{
	SoJson doc;
	memset(out, 0, sizeof(*out));
	if (so_json_parse(&doc, text, len) < 0 || so_json_type(&doc) != SO_JSON_OBJECT)
		return -1;
	so_json_get_string(&doc, "device_code", out->device, sizeof(out->device), "");
	so_json_get_string(&doc, "user_code", out->user, sizeof(out->user), "");
	so_json_get_string(&doc, "verification_uri", out->verify, sizeof(out->verify), "");
	out->expires_s = (u32)so_json_get_long(&doc, "expires_in", 600);
	out->interval_s = (u32)so_json_get_long(&doc, "interval", 5);
	if (out->expires_s < 30 || out->expires_s > 3600)
		out->expires_s = 600;
	if (out->interval_s < 1 || out->interval_s > 120)
		out->interval_s = 5;
	return out->device[0] && out->user[0] ? 0 : -1;
}

int so_yg_form_escape(const char *in, char *out, int size)
{
	static const char hex[] = "0123456789ABCDEF";
	int n = 0;
	for (; *in; in++) {
		unsigned char c = (unsigned char)*in;
		int plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
			c == '_' || c == '.' || c == '~';
		if (n + (plain ? 1 : 3) >= size)
			return -1;
		if (plain) {
			out[n++] = (char)c;
		} else {
			out[n++] = '%';
			out[n++] = hex[c >> 4];
			out[n++] = hex[c & 15];
		}
	}
	out[n] = '\0';
	return n;
}
