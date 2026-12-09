/* One Wii client's YouGame search (so_yg.c + so_ygws.c, unchanged) on the
 * host: STUN-less (LAN address only), against a test site (yg_fixture.py).
 * Acts as the player: when the sign-in code shows, searches again. On a
 * match, prints it, then proves the punched path with 20 numbered datagrams
 * each way and prints the round-trip times.
 *
 * usage: yg_e2e SITE PORT BUILD_SHA [direct CODE]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "so_config.h"
#include "so_platform.h"
#include "so_socket.h"
#include "so_util.h"
#include "so_yg.h"

int main(int argc, char **argv)
{
	SoConfig cfg;
	SoSearch search;
	SoMmServers servers;
	u16 port;
	u32 start, retries = 0;
	if (argc < 4)
		return 2;
	port = (u16)atoi(argv[2]);
	so_config_defaults(&cfg);
	strlcpy(cfg.yg_site, argv[1], sizeof(cfg.yg_site));
	strlcpy(cfg.yg_build_sha, argv[3], sizeof(cfg.yg_build_sha));
	strlcpy(cfg.yg_version, "melee-wii-test", sizeof(cfg.yg_version));
	cfg.provider = SO_PROVIDER_YOUGAME;
	memset(&search, 0, sizeof(search));
	memset(&servers, 0, sizeof(servers));
	search.mode = SO_MODE_UNRANKED;
	if (argc > 5 && !strcmp(argv[4], "direct")) {
		/* the code as the game hands it over: full-width Shift-JIS */
		const char *c = argv[5];
		int n = 0;
		search.mode = SO_MODE_DIRECT;
		for (; *c && n + 2 <= SO_CONNECT_CODE_MAX; c++) {
			u16 w = *c >= 'A' && *c <= 'Z' ? 0x8260 + (*c - 'A') : *c >= '0' && *c <= '9' ? 0x824F + (*c - '0') : 0x8194;
			search.connect_code[n++] = (u8)(w >> 8);
			search.connect_code[n++] = (u8)w;
		}
		search.connect_code_len = (u8)n;
	}
	if (so_socket_open(port) < 0) {
		printf("bind failed\n");
		return 2;
	}
	so_yg_start(&cfg, &search, &servers, port);
	start = so_time_ms();
	while (so_time_ms() - start < 60000) {
		so_yg_poll();
		if (so_yg_state() == SO_MM_ERROR) {
			if (strncmp(so_yg_error(), "YouGame: go to", 14) == 0 && retries++ < 10) {
				printf("[%u] shown on the TV: %s\n", port, so_yg_error());
				so_sleep_us(1500000);	/* the player approves on a phone */
				so_yg_start(&cfg, &search, &servers, port);
				continue;
			}
			printf("[%u] ERROR: %s\n", port, so_yg_error());
			return 1;
		}
		if (so_yg_state() == SO_MM_MATCHED) {
			const SoMatchResult *r = so_yg_result();
			const SoMmPlayer *o = &r->players[1 - r->local_player_index];
			char ip[16];
			u32 i, got = 0, rtt_sum = 0, rtt_max = 0, t0, pings;
			so_format_ipv4(o->addr, ip, sizeof(ip));
			printf("[%u] MATCHED match=%s me=port%d host=%d opponent=%s at %s:%u\n", port, r->match_id,
				r->local_player_index + 1, r->is_host, o->display_name, ip, (unsigned)o->udp_port);
			/* the path the netplay will use: ping/pong both ways */
			t0 = so_time_ms();
			{
				const char *e = getenv("YG_PINGS");
				pings = e ? (u32)atoi(e) : 20;
			}
			for (i = 0; i < pings && so_time_ms() - t0 < 60000;) {
				u8 b[64];
				u32 a, sent = so_time_ms(), now;
				u16 p;
				int n;
				b[0] = 'P';
				memcpy(b + 1, &sent, 4);
				so_socket_send(o->addr, o->udp_port, b, 5);
				so_sleep_us(20000);
				while ((n = so_socket_receive(&a, &p, b, sizeof(b), NULL)) > 0) {
					if (b[0] == 'P' && n == 5) {
						b[0] = 'R';
						so_socket_send(a, p, b, 5);
					} else if (b[0] == 'R' && n == 5) {
						u32 then;
						memcpy(&then, b + 1, 4);
						now = so_time_ms();
						rtt_sum += now - then;
						if (now - then > rtt_max)
							rtt_max = now - then;
						got++;
					}
				}
				i++;
			}
			printf("[%u] path: %u/%u pongs, rtt avg %u ms max %u ms\n", port, got, pings, got ? rtt_sum / got : 0, rtt_max);
			so_sleep_us(1500000);	/* answer the other side's last pings, report sent */
			{
				u8 b[64];
				u32 a;
				u16 p;
				int n;
				while ((n = so_socket_receive(&a, &p, b, sizeof(b), NULL)) > 0)
					if (b[0] == 'P' && n == 5) {
						b[0] = 'R';
						so_socket_send(a, p, b, 5);
					}
			}
			so_yg_stop();
			so_sleep_us(300000);
			return got ? 0 : 1;
		}
		so_sleep_us(5000);
	}
	printf("[%u] TIMEOUT state %d\n", port, so_yg_state());
	return 1;
}
