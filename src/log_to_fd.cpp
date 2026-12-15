#include <sys/types.h>
#include <stdio.h>
#include <time.h>
#include <stdint.h>
#include <unistd.h>
#include <string.h>
#include "log_to_fd.h"

#include <sys/syscall.h>
#define gettid() syscall(SYS_gettid)

static uint32_t get_threadid()
{
#ifdef WIN32
	return GetCurrentThreadId();
#else
#ifdef __AIX64__
	return 1;
#else
	return gettid();
#endif
#endif // WIN32
}

int	g_log_fd = -1;
int g_loglevel = loginfo;

//日志的fd
int printf_to_log_fd(int level, const char *format, ...)
{//输出到错误日志。
	if (g_log_fd <= 0)
	{
		return 0;
	}
	if (level < g_loglevel)
	{
		return 0;
	}
	va_list args;
	char	buffer[64];
	time_t tmnow = 0;
	struct tm* tminfo = NULL;
	tmnow = time(NULL);
	tminfo = localtime(&tmnow);
	strftime(buffer, sizeof(buffer) - 1, "%Y-%m-%d %H:%M:%S ", tminfo);
	dprintf(g_log_fd, "%s[tid:%d] ", buffer, get_threadid());
	
	va_start(args, format);
	vdprintf(g_log_fd, format, args);
	va_end(args);
	return 0;
}

void set_log_fd(int fd, int loglevel)
{
	g_log_fd = fd;
	g_loglevel = loglevel;
}

//错误的fd，通常是无法继续时，展示给用户看的。能简单排查问题。
int g_err_fd = -1;
void set_err_fd(int fd)
{
	g_err_fd = fd;
}
int printf_err_fd(const char *format, ...)
{//输出到用户界面的。
	va_list args;
	va_start(args, format);
	vdprintf(g_err_fd, format, args);
	va_end(args);
	return 0;
}
