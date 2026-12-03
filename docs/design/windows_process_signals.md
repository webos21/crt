# Windows Process-Directed Signals (SIG-03)

Status: **accepted** (2026-12-03). The two prerequisite fixes are implemented; delivery is not. Linux and macOS use the kernel and are the behavior reference.
This builds on [signal delivery](signal_delivery.md#kill-and-the-pid-domain-2026-12-02) and its
thread-directed Windows backend. Interactive [job control](job_control.md) and console Ctrl-C are not part of it.

## First scope

`kill(pid, SIGTERM)` from a CRT process to **its own unreaped CRT child** (`pid > 0`, made by `fork()` or
`posix_spawn()`). The target applies its own mask and disposition. The sender never turns `SIGTERM` into
`TerminateProcess()`. What cannot be delivered fails with an error.

Every other case keeps today's result (`ENOSYS`, or the existing signal 0 and `SIGKILL` behavior): other
signals, processes that are not the caller's children, native targets, process groups, `pid` 0 and -1.
Groups belong to SIG-04 and enabling `timeout` to SIG-05.

## Current behavior that constrains the design

- Delivery exists only inside one process (`pthread_kill()`, `raise()`, hardware faults).
- A program linked with the fork-capable relaunch (mksh, toybox, the tests) runs as two processes: the PID the
  parent holds only waits, and user code runs in a second one, also for a spawned child. `SIGKILL` of that PID
  ends the waiter and **leaves the program running** (reproduced 2026-12-03; an owned spawn group ends both).
- A `posix_spawn()` or `execve()` child does not inherit ignored dispositions: only the mask and the
  default-reset set are passed on.
- The CRT cannot tell whether an executable speaks the CRT bootstrap protocol
  ([PAL-03](windows_fork_emulation.md#native-child-selection-pal-03)), and this design adds no classifier.
- `execve()` starts a new process with a new PID and the caller waits for it. A successor that ends by a signal
  is reported as `_exit(127)`; a signal or `SIGKILL` sent to the old PID reaches only the waiter.
- Injected delivery cannot interrupt a thread inside operating-system code. `poll()` checks only child exits,
  and `waitpid(-1)` can already use all 64 handles of `WaitForMultipleObjects()`.
- `setpgid()` only updates a CRT variable. It does not create the Job Object that group `kill()` addresses.
- `vfork()` is `fork()`.

## Prerequisites, independent of delivery

1. **Liveness** (done). `kill()` decides "exited" from the process handle's signaled state, so exit code 259
   is not "alive". Only a process that refuses `SYNCHRONIZE` is still judged by its code.
2. **`execve()` status** (done). The waiter ends with the successor's signal tag instead of 127, so
   `waitpid()` and `SIGCHLD` report the same cause as for a direct child.
3. **Relaunch waiter** (open), before the channel passes through it. `SIGKILL` of the waiter ends the program
   and `waitpid()` reports it. This is limited to the relaunch pair the CRT owns: `SIGKILL` of a positive PID
   does not become a kill of the process tree the program started. The test holds a handle of the process that
   runs `main()` and checks that both ended. Then replay `crt-cli` cancellation, which uses an owned group.
4. **Ignored dispositions** (open), as an independent regression, following Bionic's spawn rules: `SIG_IGN` is
   kept, caught handlers become default, `POSIX_SPAWN_SETSIGDEF` overrides an inherited ignore, and the state
   survives the relaunch.

## Channel

Identity and permission are separate questions. The first scope needs neither a name lookup nor an ACL: the
**parent creates** an unnamed section and event for each child and gives that child the only other handles.

- `fork()` and `posix_spawn()` create the channel with the child suspended and pass the handles into it through
  the existing bootstrap/fork handshake. They are never inheritable by third processes. The exact transport is
  fixed in step 1.
- A relaunch waiter never claims. It passes the handles on to the process that runs user code, which does.
- The child registry owns the parent's handles and releases them with the child.
- The section holds a protocol version, one state-and-pending word and the receiver's claim. The sender is
  always the parent, so its PID is known to the receiver and need not be trusted from shared memory.
- State is **unclaimed**, **ready** or **closed**. A CRT child claims the channel before user code; a `fork()`
  child before the fork handshake completes. A child launched with `CRT_SPAWN_NATIVE_WINDOWS` gets no channel.

Delivery to arbitrary PIDs is a later extension. It needs name-based discovery and therefore, as part of its
contract: an explicit DACL, refusal when the name already exists, verification of the target process behind the
object, a permission rule (`EPERM`) and defined behavior across logon sessions. PID plus creation time only
rejects reuse; it authenticates nothing.

## Sending and what success means

`kill()` returns 0 when the target's channel has **accepted** the request. It does not mean a handler ran or the
process ended, and there is no acknowledgement.

- **Acceptance is one atomic step:** the sender's compare-and-swap that sets the pending bit while the state is
  ready. From then on the result is 0 and no sender removes the bit. A retraction could erase the same bit
  another sender had already been told was accepted.
- The sender then sets the event, which only hurries the receiver. The receiver also rereads the word on a
  bounded timeout (at most one second), so a failed notification delays an accepted request and cannot lose it.
  That bound is the recheck interval, not a delivery guarantee. Tests force the notification to fail, and cover
  a `TERM`-to-`KILL` grace period shorter than the interval.
- Child exited: `ESRCH`. Closed or no channel: `ENOSYS`.
- **Unclaimed** child: an unknown program that is not hinted as native looks the same whether it is still
  starting or will never claim. `kill()` waits for claim or exit only until a short grace period **measured from
  the spawn** has passed, then returns `ENOSYS`; later calls return at once. No call to a ready, closed or old
  child waits. `kill()` has no caller deadline to honor, so the grace period is a small fixed bound, chosen from
  measured CRT startup times in step 1.

## Receiving

- One receiver per process moves channel bits into a new **process-pending** set. It never runs a user handler.
  Whether to reuse the existing lazy signal pump or add a thread is decided by measurement in step 1.
- Standard signals coalesce: concurrent sends before delivery are one delivery. `SA_SIGINFO` sees
  `si_code = SI_USER`, `si_pid` the parent, `si_uid` 0.
- A signal blocked by every CRT thread stays process-pending until one unblocks it. Otherwise it goes to the
  initial thread if unblocked there, else to another thread that does not block it.
- Disposition is read at delivery. Ignored: discard. Default: the process ends with `CRT_EXIT_SIGNAL_TAG`, so
  `waitpid()` reports "killed by `SIGTERM`"; this does not wait for threads parked in blocking calls. Caught:
  handed to the chosen thread through the existing thread-directed path.
- A request is never recorded as a child exit: externally sent signals and the registry's polled `SIGCHLD`
  stay separate when the signal set grows.
- A `fork()` child starts with nothing pending; mask and ignored/default inheritance are unchanged.

## Waits

Caught handlers only. Ignored and default-ignored signals never end a wait.

| Wait | After the handler ran |
| --- | --- |
| `poll`, `ppoll`, `select`, `pselect` | `EINTR`, regardless of `SA_RESTART` |
| `sigsuspend`, `nanosleep` | `EINTR` (existing) |
| `waitpid` without `WNOHANG` | a child already waitable is returned; else `EINTR`, or continue with `SA_RESTART` |
| CRT mutex, condition, join and semaphore waits | the existing behavior of each wait |
| `execve()`'s internal wait | never returns `EINTR` once the successor started |
| blocking `read()`/`write()` and other system calls | handler delayed until the call returns; unbounded |

The last row delays a caught handler only. It does not affect the default action. Making that I/O interruptible
(overlapped I/O) is separate work.

`pselect()`/`ppoll()` must record the thread's handler-run count before installing the temporary mask and test
it in the wait loop, so delivery between the two is not lost. `waitpid(-1)` with a full child table cannot add a
wake event and waits in short slices instead.

## `execve()` forwarding

A separate change after the status fix. Success from `kill()` is a promise that survives `execve()`: Linux keeps
the pending set and the mask across it, so an accepted request, blocked ones included, **must reach the new
receiver**. It is not dropped because the successor started.

Not yet designed, and to be settled before the channel is implemented:

- whether a new request is accepted while the successor is being started, and by whom;
- what happens to accepted requests when the successor's bootstrap or resume fails, or when it turns out to be
  native;
- what a handler already running at `execve()` counts as;
- that `SIGKILL` on the old PID does not leave the successor running;
- that the successor's exit cause reaches the original parent unchanged.

Until forwarding is enabled, delivery is for internal validation only, not a release contract, and Toybox
`timeout` (which runs its command through `fork()` and `execve()`) stays disabled.

## Implementation order

Each step lands with tests on Windows x64 and arm64.

1. Prerequisites.
2. Channel, claim and `kill(child, SIGTERM)` with default and ignored dispositions: status seen by `waitpid()`
   and `SIGCHLD`, native and hinted-native children, exited child, startup grace, closed on `execve()`.
3. Process-pending set and caught handlers: coalescing, concurrent senders, all-blocked then unblock,
   `siginfo`, compute loop, sleeping thread, `fork()` child.
4. Wait table, including delivery between mask installation and wait, and a full child table.
5. `execve()` forwarding.

Step 2 also measures startup time, thread and handle counts on process-heavy shell and `configure` runs,
comparing pump reuse with a dedicated receiver, and checks that fd snapshots and handle inheritance are unchanged.

## Later

- **SIG-04:** show the real `fork()`/`execve()` group path first, since `setpgid(0, 0)` creates no owned job.
  For group delivery the default candidate is Linux's rule, success when at least one member accepted; that
  success must not be read as "the whole group ended".
- **SIG-05:** enable `timeout` after SIG-04 and `execve()` forwarding.
- Other catchable signals, arbitrary PIDs.
