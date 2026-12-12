/* slippi_online/so_logsend.c
 * The online log, sent when going online fails (see so_logsend.h).
 */
#include "so_logsend.h"
#include "so_socket.h"
#include "so_tcp.h"
#include "so_tls.h"
#include <stdlib.h>
#include "so_util.h"
#include "../launcher.h"
#include "string.h"

#define TAIL_SIZE (16 * 1024)
#define EVERY_MS (120 * 1000)

static volatile int s_busy;
static volatile u32 s_last_ms;
static char s_why[64];
static char s_tail[TAIL_SIZE];
static char s_head[512];

static void url_escape(const char *in, char *out, int size)
{
	static const char hex[] = "0123456789ABCDEF";
	int n = 0;
	for (; *in && n < size - 4; in++) {
		unsigned char ch = (unsigned char)*in;
		if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '.') {
			out[n++] = (char)ch;
		} else {
			out[n++] = '%';
			out[n++] = hex[ch >> 4];
			out[n++] = hex[ch & 15];
		}
	}
	out[n] = '\0';
}

/* One POST of the log: over TLS (443) or plain (80). 0 when the collector
 * said it has it. Its own connection each time (malloc'd): a stuck one never
 * holds the next attempt's. */
static int post_buf(u32 addr, int tls, const char *hbuf, int head, const char *body, int len);

static int post(u32 addr, int tls, int head, int len)
{
	return post_buf(addr, tls, s_head, head, s_tail, len);
}

static int post_buf(u32 addr, int tls, const char *hbuf, int head, const char *body, int len)
{
	char answer[64];
	int n, ok;
	SoTls *t = (SoTls *)malloc(sizeof(SoTls));
	if (t == NULL)
		return -1;
	if (so_tls_open(t, SO_LOGSEND_HOST, addr, tls ? 443 : 80, tls, 10000) < 0) {
		so_log("logsend: %s connection failed (%s)", tls ? "TLS" : "plain", so_tls_error_text(t));
		free(t);
		return -1;
	}
	if (so_tls_write(t, hbuf, (u32)head) < 0 || so_tls_write(t, body, (u32)len) < 0) {
		so_tls_close(t);
		free(t);
		return -1;
	}
	n = so_tls_read(t, answer, sizeof(answer) - 1, 8000);
	answer[n > 0 ? n : 0] = '\0';
	so_tls_close(t);
	free(t);
	ok = strncmp(answer, "HTTP/1.1 200", 12) == 0;
	if (!ok)
		so_log("logsend: %s: the collector did not confirm (%.20s)", tls ? "TLS" : "plain", answer);
	return ok ? 0 : -2;
}

static u32 SendThread(void *unused)
{
	char why[200];
	u32 addr;
	int len, head, how;
	(void)unused;
	so_sleep_us(3000000);	/* the lines that follow the error, too */
	len = so_log_tail(s_tail, sizeof(s_tail));
	url_escape(s_why, why, sizeof(why));
	head = so_snprintf(s_head, sizeof(s_head),
		"POST /log?v=%s&why=%s HTTP/1.1\r\nHost: %s\r\nUser-Agent: melee-wii\r\nContent-Type: text/plain\r\n"
		"Content-Length: %d\r\nConnection: close\r\n\r\n", MELEE_WII_VERSION, why, SO_LOGSEND_HOST, len);
	if (so_resolve(SO_LOGSEND_HOST, &addr) < 0) {
		so_log("logsend: the log collector's name could not be looked up");
		s_busy = 0;
		return 0;
	}
	/* TLS first (a network that blocks or rewrites plain HTTP still lets it
	 * through), plain HTTP when TLS fails */
	/* three tries, a pause between (owner 12-11: logs more reliably; a Wi-Fi Wii's first try can fail) */
	how = 0;
	for (int attempt = 0; attempt < 3 && how == 0; attempt++) {
		if (attempt)
			so_sleep_us(2000000);
		how = post(addr, 1, head, len) == 0 ? 1 : post(addr, 0, head, len) == 0 ? 2 : 0;
	}
	so_log("logsend: %u bytes of log %s", (unsigned)len, how == 1 ? "sent (TLS)" : how == 2 ? "sent (plain)" : "NOT sent");
	s_busy = 0;
	return 0;
}

/* A given text (the last run's crash report, launcher/update.c), sent now
 * from the caller's thread: TLS, then plain. 0 when the collector has it. */
int so_logsend_post_text(const char *why, const char *text, int len)
{
	char head[512], esc[200];
	u32 addr;
	int n;
	if (text == NULL || len <= 0 || so_local_ip() == 0)
		return -1;
	url_escape(why ? why : "", esc, sizeof(esc));
	n = so_snprintf(head, sizeof(head),
		"POST /log?v=%s&why=%s HTTP/1.1\r\nHost: %s\r\nUser-Agent: melee-wii\r\nContent-Type: text/plain\r\n"
		"Content-Length: %d\r\nConnection: close\r\n\r\n", MELEE_WII_VERSION, esc, SO_LOGSEND_HOST, len);
	if (so_resolve(SO_LOGSEND_HOST, &addr) < 0)
		return -1;
	if (post_buf(addr, 1, head, n, text, len) == 0 || post_buf(addr, 0, head, n, text, len) == 0) {
		so_log("logsend: the last run's crash report sent (%d bytes)", len);
		return 0;
	}
	so_log("logsend: the last run's crash report NOT sent");
	return -1;
}

/* (a send stuck longer than this, in a connect that never returns, no longer
 * holds the next one back) */
#define STUCK_MS 30000
static volatile u32 s_busy_since;

void so_logsend_trigger(const char *why)
{
	u32 now = so_time_ms();
	int routine = why != NULL && strncmp(why, "online game over", 16) == 0;
	if (so_local_ip() == 0)
		return;
	if (s_busy && now - s_busy_since < STUCK_MS)
		return;
	/* errors always go; a game's routine log at most every two minutes */
	if (routine && s_last_ms && now - s_last_ms < EVERY_MS)
		return;
	s_busy = 1;
	s_busy_since = now;
	if (routine)
		s_last_ms = now ? now : 1;
	strlcpy(s_why, why ? why : "", sizeof(s_why));
	if (so_thread_start(SendThread, NULL, NULL, 64 * 1024, 0) < 0)
		s_busy = 0;
}
