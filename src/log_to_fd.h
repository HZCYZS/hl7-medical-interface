#pragma once

#include <stdarg.h>

typedef enum _loglevel
{
	logdbg,
	loginfo,
	logwarm,
	logerr,
	lognone,
}loglevel;

int printf_to_log_fd(int level, const char *format, ...);
void set_log_fd(int fd, int loglevel);
void set_err_fd(int fd);

