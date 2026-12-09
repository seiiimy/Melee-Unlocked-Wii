/* slippi_online/so_ygws.h
 * The YouGame session on a thread of its own (it blocks on DNS, TLS and
 * sockets): sign-in (OAuth device code, shown on the TV; the refresh token
 * kept in /slippi/yougame.json beside user.json), this copy's
 * build, the match ticket, the queue (or a Direct room), the room's
 * candidate exchange, and the room kept open for the match.
 *
 * Everything the site and Rooms answer is theirs: this client never makes
 * up a build, ticket or player. The network thread (so_yg.c) owns the UDP
 * socket: STUN before, the punch after.
 */
#ifndef SO_YGWS_H
#define SO_YGWS_H
#include "global.h"
#include "so_yg_msg.h"

#define SO_YG_SESSION_PATH "/slippi/yougame.json"
#define SO_YG_SITE_DEFAULT "https://yougame.co"
#define SO_YG_SLUG_DEFAULT "melee-unlocked"

typedef struct {
	char site[64];	/* https://host (http://host:port: a test site) */
	char slug[48];
	char version[32];	/* this copy's own version, as the ticket's copy_version */
	char build_path[64];	/* this program (its SHA-256 names the build to the site) */
	char build_sha[65];	/* or the SHA-256 given (tests) */
	char room[24];	/* a room's code; "" for the queue */
	char direct[24];	/* Direct: the opponent's code ("ABCD#123") */
	char lan[32], ext[32];	/* "a.b.c.d:port", "" when unknown */
	/* made on the network thread (so_entropy is not shared) */
	u64 token;	/* our probes carry it: nonzero */
	char match[40];	/* "yg-" + 16 hex: the match's id if we are seat 0 */
	char player_id[33];	/* 32 hex, this run's anonymous id */
} SoYgwsParams;

typedef enum {
	SO_YGWS_IDLE = 0,
	SO_YGWS_SIGNIN,	/* waiting for the player to approve the code */
	SO_YGWS_CONNECTING,	/* sign-in, build, ticket */
	SO_YGWS_QUEUED,
	SO_YGWS_ROOM,	/* in the match's room, exchanging candidates */
	SO_YGWS_PEER,	/* the opponent's candidate is here (so_ygws_take_peer) */
	SO_YGWS_FAILED,
} SoYgwsState;

typedef struct {
	int my_slot;	/* 0-based; 0 decides */
	SoYgSeat me, them;
	SoYgCand peer;
	u64 my_token;	/* our probes carry it */
	char match[40];	/* seat 0's "yg-..." */
	char my_name[48];
} SoYgwsPeer;

int so_ygws_start(const SoYgwsParams *params);
/* Leaves (never waits). */
void so_ygws_cancel(void);
SoYgwsState so_ygws_state(void);
/* SO_YGWS_PEER: copies the opponent once; returns 0, or < 0. */
int so_ygws_take_peer(SoYgwsPeer *out);
void so_ygws_error(char *out, int size);
/* SO_YGWS_SIGNIN: "Go to <url> and enter <code>" */
void so_ygws_signin_text(char *out, int size);
/* The room relay, when the punch found no way (yougame_link.cpp
 * own_udp_relay, yougame_room_relay.h): every seat says mu-relay-ok and
 * waits 5 s for the others; then the match's datagrams ride the room as
 * {t:"msg",d:{k:"mu.relay",s:<port>,p:[[<to port>,"<base64>"],...]}},
 * one message every 16 ms. so_ygws_relay_agree starts the agreement;
 * so_ygws_relay_state: 0 waiting, 1 on (so_socket's relay hook set), -1
 * not agreed. */
void so_ygws_relay_agree(void);
int so_ygws_relay_state(void);
void so_ygws_relay_off(void);
/* The punch's outcome, for the room (linkReport). */
void so_ygws_report(int ok, const char *via, u32 ms);
#endif
