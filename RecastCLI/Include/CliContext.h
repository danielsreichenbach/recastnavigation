#ifndef CLI_CONTEXT_H
#define CLI_CONTEXT_H

#include "Recast.h"

#ifdef __GNUC__
#include <stdint.h>
typedef int64_t TimeVal;
#else
typedef __int64 TimeVal;
#endif

TimeVal getPerfTime();
int getPerfTimeUsec(const TimeVal duration);

/// rcContext implementation for CLI usage.
/// Logs to stderr, provides high-resolution timing.
class CliContext : public rcContext
{
	TimeVal m_startTime[RC_MAX_TIMERS];
	TimeVal m_accTime[RC_MAX_TIMERS];

public:
	CliContext();

protected:
	virtual void doResetLog();
	virtual void doLog(const rcLogCategory category, const char* msg, const int len);
	virtual void doResetTimers();
	virtual void doStartTimer(const rcTimerLabel label);
	virtual void doStopTimer(const rcTimerLabel label);
	virtual int doGetAccumulatedTime(const rcTimerLabel label) const;
};

#endif // CLI_CONTEXT_H
