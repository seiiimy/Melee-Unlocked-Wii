/* slippi_online/so_logsend.c
 * The online log, sent when going online fails (see so_logsend.h).
 */
#include "so_logsend.h"
#include "so_socket.h"
#include "so_tcp.h"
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

static u32 SendThread(void *unused)
{
	char why[200], answer[64];
	u32 addr;
	s32 sock;
	int len, head, r;
	(void)unused;
	so_sleep_us(3000000);	/* the lines that follow the error, too */
	len = so_log_tail(s_tail, sizeof(s_tail));
	url_escape(s_why, why, sizeof(why));
	if (so_resolve(SO_LOGSEND_HOST, &addr) < 0 || (sock = so_tcp_connect(addr, 80)) < 0) {
		so_log("logsend: the log collector could not be reached");
		s_busy = 0;
		return 0;
	}
	head = so_snprintf(s_head, sizeof(s_head),
		"POST /log?v=%s&why=%s HTTP/1.1\r\nHost: %s\r\nUser-Agent: melee-wii\r\nContent-Type: text/plain\r\n"
		"Content-Length: %d\r\nConnection: close\r\n\r\n", MELEE_WII_VERSION, why, SO_LOGSEND_HOST, len);
	r = so_tcp_send(sock, s_head, (u32)head) < 0 || so_tcp_send(sock, s_tail, (u32)len) < 0;
	answer[0] = '\0';
	if (!r) {
		int n = so_tcp_recv(sock, answer, sizeof(answer) - 1, 5000);
		answer[n > 0 ? n : 0] = '\0';
	}
	so_tcp_close(sock);
	so_log("logsend: %u bytes of log sent (%s)", (unsigned)len,
		strncmp(answer, "HTTP/1.1 200", 12) == 0 ? "received" : "no answer");
	s_busy = 0;
	return 0;
}

void so_logsend_trigger(const char *why)
{
	u32 now = so_time_ms();
	if (s_busy || so_local_ip() == 0 || (s_last_ms && now - s_last_ms < EVERY_MS))
		return;
	s_busy = 1;
	s_last_ms = now ? now : 1;
	strlcpy(s_why, why ? why : "", sizeof(s_why));
	if (so_thread_start(SendThread, NULL, NULL, 16 * 1024, 0) < 0)
		s_busy = 0;
}
