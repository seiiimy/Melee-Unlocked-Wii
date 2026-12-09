/* Host stand-ins for the parts of the Wii platform the YouGame provider
 * uses beyond so_platform_host.c: the session's UDP socket (so_socket.h),
 * the online heap, and files under $YG_ROOT (so /slippi/yougame.json is
 * a per-client file). Tests only. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "so_platform.h"
#include "so_socket.h"

static int s_udp = -1;
static u16 s_port;

int so_socket_open(u16 port)
{
	struct sockaddr_in me;
	s_udp = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&me, 0, sizeof(me));
	me.sin_family = AF_INET;
	me.sin_port = htons(port);
	if (bind(s_udp, (struct sockaddr *)&me, sizeof(me)) < 0)
		return -1;
	fcntl(s_udp, F_SETFL, O_NONBLOCK);
	s_port = port;
	return 0;
}

int so_socket_send(u32 addr, u16 port, const void *data, u32 len)
{
	struct sockaddr_in to;
	memset(&to, 0, sizeof(to));
	to.sin_family = AF_INET;
	to.sin_addr.s_addr = addr;	/* network byte order, as on the Wii */
	to.sin_port = htons(port);
	return (int)sendto(s_udp, data, len, 0, (struct sockaddr *)&to, sizeof(to));
}

int so_socket_receive(u32 *addr, u16 *port, void *buf, u32 size, u64 *arrived_us)
{
	struct sockaddr_in from;
	socklen_t fl = sizeof(from);
	ssize_t n = recvfrom(s_udp, buf, size, 0, (struct sockaddr *)&from, &fl);
	if (n < 0)
		return 0;
	*addr = from.sin_addr.s_addr;
	*port = ntohs(from.sin_port);
	if (arrived_us)
		*arrived_us = so_time_us();
	return (int)n;
}

void so_socket_flush(void)
{
	u8 b[2048];
	u32 a;
	u16 p;
	while (so_socket_receive(&a, &p, b, sizeof(b), NULL) > 0)
		;
}

u32 so_local_ip(void)
{
	return htonl(0x7F000001);
}

void *so_malloc(u32 size)
{
	return calloc(1, size);
}

static void full(const char *path, char *out, int size)
{
	const char *root = getenv("YG_ROOT");
	snprintf(out, size, "%s%s", root && path[0] == '/' ? root : "", path);
}

int so_write_file(const char *path, const void *buf, u32 size)
{
	char p[256];
	FILE *f;
	full(path, p, sizeof(p));
	f = fopen(p, "wb");
	if (!f)
		return -1;
	fwrite(buf, 1, size, f);
	fclose(f);
	return 0;
}

int so_read_file(const char *path, void *buf, u32 size)
{
	char p[256];
	FILE *f;
	size_t n;
	full(path, p, sizeof(p));
	f = fopen(p, "rb");
	if (!f)
		return -1;
	n = fread(buf, 1, size, f);
	fclose(f);
	return (int)n;
}

void *so_file_open(const char *path, int *error)
{
	FILE *f = fopen(path, "rb");
	*error = f ? 0 : errno;
	return f;
}

int so_file_read_at(void *file, u32 offset, u8 *out, u32 size, u8 *bounce, u32 bounce_size)
{
	(void)bounce;
	(void)bounce_size;
	fseek((FILE *)file, (long)offset, SEEK_SET);
	return (int)fread(out, 1, size, (FILE *)file);
}

void so_file_close(void *file)
{
	fclose((FILE *)file);
}
const char *volatile so_phase;
