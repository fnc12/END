/* What hloop_run does when it starts, for a loop that is advanced by hloop_process_events alone
 * (the agent server, from the core's update; no thread runs the loop):
 * - the loop runs: a new loop is "stopped", and hloop_process_events drops the events it polled
 *   while it is;
 * - it runs on this thread: libhv closes a socket at once only on the loop's thread (hio_close;
 *   elsewhere it posts the close to the loop, which then posts it again). The core is called from
 *   one thread at a time, but the macOS client's serial dispatch queue may run it on another thread
 *   each time, so the server says which thread it is on before each use.
 * The loop's struct is libhv's (event/hevent.h, not an installed header). */
#include "hevent.h"
#include "hthread.h"

void end_editor_agent_loop_adopt(hloop_t* loop) {
    loop->status = HLOOP_STATUS_RUNNING;
    loop->tid = hv_gettid();
}
