/* proxyfast.c - mGBA's drawing thread (src/feature/thread-proxy.c, included whole), kept awake while there is something to draw.
 *
 * After each picture the thread goes to sleep until it is next woken, even with the next picture's lines already in its queue. Aria does its thinking first and then all its
 * lines come at once, so that was the rule: the wakings came while it was still at the last picture, and it slept until the frame after. Half of all pictures were lost. */
#include <mgba/feature/thread-proxy.h>
#include <mgba-util/threading.h>
#define ConditionWait(C, M) do { \
	if ((C) == &proxyRenderer->toThreadCond && RingFIFOSize(&proxyRenderer->dirtyQueue) && proxyRenderer->threadState != PROXY_THREAD_STOPPED) break; \
	(ConditionWait)(C, M); \
} while (0)
#include "feature/thread-proxy.c"
