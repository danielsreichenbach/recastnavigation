#include "CliContext.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#if defined(WIN32)

#include <windows.h>

TimeVal getPerfTime()
{
	__int64 count;
	QueryPerformanceCounter((LARGE_INTEGER*)&count);
	return count;
}

int getPerfTimeUsec(const TimeVal duration)
{
	static __int64 freq = 0;
	if (freq == 0)
		QueryPerformanceFrequency((LARGE_INTEGER*)&freq);
	return (int)(duration*1000000 / freq);
}

#else

#include <sys/time.h>

TimeVal getPerfTime()
{
	timeval now;
	gettimeofday(&now, 0);
	return (TimeVal)now.tv_sec*1000000L + (TimeVal)now.tv_usec;
}

int getPerfTimeUsec(const TimeVal duration)
{
	return (int)duration;
}

#endif

CliContext::CliContext()
{
	resetTimers();
}

void CliContext::doResetLog()
{
}

void CliContext::doLog(const rcLogCategory category, const char* msg, const int len)
{
	if (!len) return;
	const char* prefix = "";
	switch (category)
	{
		case RC_LOG_PROGRESS: prefix = ""; break;
		case RC_LOG_WARNING:  prefix = "WARNING: "; break;
		case RC_LOG_ERROR:    prefix = "ERROR: "; break;
	}
	fprintf(stderr, "%s%.*s\n", prefix, len, msg);
}

void CliContext::doResetTimers()
{
	for (int i = 0; i < RC_MAX_TIMERS; ++i)
		m_accTime[i] = -1;
}

void CliContext::doStartTimer(const rcTimerLabel label)
{
	m_startTime[label] = getPerfTime();
}

void CliContext::doStopTimer(const rcTimerLabel label)
{
	const TimeVal endTime = getPerfTime();
	const TimeVal deltaTime = endTime - m_startTime[label];
	if (m_accTime[label] == -1)
		m_accTime[label] = deltaTime;
	else
		m_accTime[label] += deltaTime;
}

int CliContext::doGetAccumulatedTime(const rcTimerLabel label) const
{
	return getPerfTimeUsec(m_accTime[label]);
}
