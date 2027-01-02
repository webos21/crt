# Windows Process-Directed Signals (SIG-03)

Status: **accepted** (2026-12-03). The four prerequisites and delivery to default, ignored and
caught dispositions are implemented; the wait table and `execve()` forwarding
are implemented, and so are the
[groups](#process-groups-sig-04) of `fork()` children (SIG-04). Linux and macOS use the kernel and are the behavior reference.
This builds on [signal delivery](signal_delivery.md#kill-and-the-pid-domain-2026-12-02) and its
thread-directed Windows backend. Interactive [job control](job_control.md) and console Ctrl-C are not part of it.

## First scope

`kill(pid, SIGTERM)` from a CRT process to **its own unreaped CRT child** (`pid > 0`, made by `fork()` or
`posix_spawn()`). The target applies its own mask and disposition. The sender never turns `SIGTERM` into
`TerminateProcess()`. What cannot be delivered fails with an error.

Every other case keeps today's result (`ENOSYS`, or the existing signal 0 and `SIGKILL` behavior): other
signals, processes that are not the caller's children, native targets, process groups, `pid` 0 and -1.
Groups belong to SIG-04 and enabling `timeout` to SIG-05.

## Windows constraints and pre-implementation behavior

- Before SIG-03, software signal delivery was limited to one process (`pthread_kill()`, `raise()`);
  hardware faults were also handled within the process.
- A program linked with the fork-capable relaunch (mksh, toybox, the tests) runs as two processes: the PID the
  parent holds only waits, and user code runs in a second one, also for a spawned child. The two end together
  (prerequisite 3), but a channel has to pass through the waiter.
- The CRT cannot tell whether an executable speaks the CRT bootstrap protocol
  ([PAL-03](windows_fork_emulation.md#native-child-selection-pal-03)), and this design adds no classifier.
- `execve()` still starts a successor with a new PID and waits for it. Before SIG-03,
  an exit caused by a signal was reported as `_exit(127)`, and a signal sent to the old PID reached only
  the waiter. The [status prerequisite](#prerequisites-independent-of-delivery) and
  [`execve()` forwarding](#execve-forwarding) describe the current behavior.
- Injected delivery cannot interrupt a thread inside operating-system code. Before SIG-03,
  `poll()` checked only for child exits. `waitpid(-1)` can still use all 64 handles of
  `WaitForMultipleObjects()`; see the current [wait rules](#waits).
- Before SIG-04, `setpgid()` only updated a CRT variable and made no Job Object for group `kill()`
  ([now](#process-groups-sig-04)).
- `vfork()` is `fork()`.

## Prerequisites, independent of delivery

1. **Liveness** (done). `kill()` decides "exited" from the process handle's signaled state, so exit code 259
   is not "alive". Only a process that refuses `SYNCHRONIZE` is still judged by its code.
2. **`execve()` status** (done). The waiter ends with the successor's signal tag instead of 127, so
   `waitpid()` and `SIGCHLD` report the same cause as for a direct child.
3. **Relaunch waiter** (done). `SIGKILL` of the waiter ends the program and `waitpid()` reports it: the program
   is created inside a [kill-on-close job](windows_fork_emulation.md#the-waiter-and-the-program-end-together-2026-12-03)
   only the waiter holds. The programs it starts stay out of that job. `crt-cli` cancellation, which uses an
   owned group, has an [unofficial driver replay on an unmodified SDK package](https://github.com/webos21/crt/blob/317d49bcdc73bb255c0dc320a34209dd90e46d77/HISTORY.md#L702-L723).
   Later replays of `crt-cli.exe` built against the signed Dev SDK 0.6.0 passed
   programmatic `SIGTERM` on both Windows architectures. Console Ctrl-C is still
   open as [SDK-04](../../TODO.md#windows-cli-cancellation).
4. **Ignored dispositions** (done), following Bionic's spawn rules: `SIG_IGN` is kept, caught handlers become
   default, `POSIX_SPAWN_SETSIGDEF` overrides an inherited ignore, and the state survives `execve()`, further
   generations and the relaunch.

## Channel

Identity and permission are separate questions. The first scope needs neither a name lookup nor an ACL: the
**parent creates** an unnamed section and event for each child and gives that child the only other handles.

- `fork()` and `posix_spawn()` create the channel with the child suspended and pass the handles into it through
  the existing bootstrap/fork handshake. They are never inheritable by third processes. The exact transport is
  fixed in step 1.
- A relaunch waiter never claims. It passes the handles on to the process that runs user code, which does.
- The child registry owns the parent's handles and releases them with the child.
- The section holds a protocol version and **one atomic word**: the PID of the current receiver (0 while
  unclaimed) and the pending bits. That word is also the target's process-pending set for these requests: no
  second copy exists, so nothing has to be moved when the receiver changes.
- The sender is always the parent, so its PID is passed with the handles and is not read from shared memory.
- A CRT child claims the channel (writes its PID) before user code; a `fork()` child before the fork handshake
  completes. A child launched with `CRT_SPAWN_NATIVE_WINDOWS` gets no channel.

Delivery to arbitrary PIDs is a later extension. It needs name-based discovery and therefore, as part of its
contract: an explicit DACL, refusal when the name already exists, verification of the target process behind the
object, a permission rule (`EPERM`) and defined behavior across logon sessions. PID plus creation time only
rejects reuse; it authenticates nothing.

## Sending and what success means

`kill()` returns 0 when the target's channel has **accepted** the request. It does not mean a handler ran or
the process ended, and there is no acknowledgement.

- **Acceptance is one atomic step:** the sender's compare-and-swap that sets the pending bit in a word that
  has a receiver. From then on the result is 0 and no sender removes the bit. A retraction could erase the
  same bit another sender had already been told was accepted.
- The sender then sets the event, which only hurries the receiver. The receiver also rereads the word on a
  bounded timeout (at most one second), so a failed notification delays an accepted request and cannot lose it.
  That bound is the recheck interval, not a delivery guarantee. Tests force the notification to fail, and cover
  a `TERM`-to-`KILL` grace period shorter than the interval.
- Child exited: `ESRCH`. No channel: `ENOSYS`.
- **Unclaimed** child: an unknown program that is not hinted as native looks the same whether it is still
  starting or will never claim. `kill()` waits for claim or exit only until a grace period **measured from the
  spawn** has passed, then returns `ENOSYS`; later calls return at once. No call to a claimed or old child
  waits. `kill()` has no caller deadline to honor, so the grace period is a small fixed bound: **2 seconds**,
  far above the measured CRT startup time.

## Receiving

- A bit is removed from the word only **at the moment of delivery**: by the process's receiver thread, or by a
  `sigprocmask()`/`sigsuspend()` that unblocks it (delivery before the call returns, as POSIX requires). The
  removal is a compare-and-swap that also checks the receiver PID, so one party delivers it.
- The receiver is its own thread, started at claim: the signal pump polls thread-pending sets and starts
  lazily, while this thread sleeps on the channel event. [Measured cost](#measured-cost-of-the-channel).
- Standard signals coalesce: concurrent sends before delivery are one delivery. `SA_SIGINFO` sees
  `si_code = SI_USER`, `si_pid` the parent, `si_uid` 0.
- A signal blocked by every CRT thread stays in the word until one unblocks it. Otherwise it goes to the
  initial thread if unblocked there, else to another thread that does not block it. Only CRT threads count.
  The CRT has no `sigpending()` yet; one added later must report these bits.
- Disposition is read at delivery. Ignored: discard. Default: the process ends with `CRT_EXIT_SIGNAL_TAG`, so
  `waitpid()` reports "killed by `SIGTERM`"; this does not wait for threads parked in blocking calls. Caught:
  handed to the chosen thread through the existing thread-directed path (the signal pump). It counts as
  delivered when the handler starts: if the thread blocks the signal or ends first, the request goes back
  to the word.
- A thread that unblocks a signal gets it before the call returns, even when the receiver took it first: it
  looks at the channel, waits for the receiver to finish any handover (the request is then pending on a
  thread), and runs what is pending on itself.
- The receiver reads the masks before the disposition, so a thread that installs a handler and then unblocks is
  never seen as unblocked with the old disposition.
- A thread is stopped for delivery only under a process-wide gate, which `exit()` closes before
  `ExitProcess()`: a stop requested from a thread already exiting would take effect after its sender is gone.
  A native `ExitProcess()` call that bypasses `exit()` is not covered.
- Both the receiver and the pump end with the last CRT thread, so neither keeps a process alive.
- A request is never recorded as a child exit: externally sent signals and the registry's polled `SIGCHLD`
  stay separate when the signal set grows.
- A `fork()` child gets its own channel with nothing pending; mask and ignored/default inheritance are
  unchanged.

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

The rules apply to any caught handler that interrupts the wait, `pthread_kill()` included. `SA_RESTART` is read
from the action in force when the handler runs. `system()` and `pclose()` retry their `waitpid()`, as Bionic's
do. An interrupted `nanosleep()` writes `rem` as the request less the time since the call, handler included.

## `execve()` forwarding

Success from `kill()` is a promise that survives `execve()`: Linux keeps the pending set and the mask across
it, so an accepted request, blocked ones included, **must reach the new receiver**.

**The channel itself is handed on.** The caller of `execve()` passes its own section and event to the successor,
as a spawn does. The original parent keeps signalling the same word and never learns that the receiver changed.
The pending bits are in the word, so there is nothing to copy, and mask and ignored dispositions are inherited
as for any program start (caught become default).

| Moment | Behavior |
| --- | --- |
| a request sent while the successor starts | accepted as usual; the word always has a receiver |
| the caller is creating the successor | it delivers nothing until the successor is tied to it, so it cannot end and leave one behind |
| creating the successor fails | the caller never stopped being the receiver; `execve()` returns its error |
| successor created, not yet claimed | the caller, now the waiter, stays the receiver for the successor |
| successor claims | it replaces the receiver PID; from then on only it removes bits, and the waiter stops listening |
| successor never claims (native, or not a CRT program) | the waiter goes on receiving for it |
| a handler already running at `execve()` | its bit was taken at delivery: delivered, never resent |

While the waiter receives for a successor it applies what an `execve()` leaves: blocked stays in the word,
ignored is discarded, anything else is the default action, which ends the successor and the waiter with
`CRT_EXIT_SIGNAL_TAG`. A caught handler of the old image never runs. A CRT successor that has not claimed yet
can therefore be ended by a request it would have caught after installing a handler; on Linux the same signal
would also have found the default disposition.

- The successor is created in the same kind of [kill-on-close job](windows_fork_emulation.md#the-waiter-and-the-program-end-together-2026-12-03)
  as a relaunched program, so `SIGKILL` of the old PID ends it, and not the processes it starts.
- Its exit cause reaches the original parent unchanged (prerequisite 2).
- The successor is created inside that job (`PROC_THREAD_ATTRIBUTE_JOB_LIST`), so a `SIGKILL` of the caller at
  any point leaves none behind. If a surrounding job does not allow nesting, it is started untied.
- A `posix_spawn()` child that is created suspended starts in the same kind of job, so killing the spawner
  before it resumes the child leaves none behind. Once the child runs, the spawner lifts the kill-on-close limit
  and closes the job: the child outlives it. A kill in the instants between resume and release ends the child.
- Both memory-copy `fork()` paths do the same for the child they copy into.
- A successor that is itself a relaunch pair passes the channel on; only the process running user code claims.

Toybox `timeout` runs its command through `fork()` and `execve()` and is enabled by SIG-05.

## Process groups (SIG-04)

`fork()`, `setpgid(0, 0)`, `execv()`, `kill(-pid, sig)` is how Toybox `timeout` runs its command. Before this,
every group call on such a child answered `ESRCH`.

- `fork()` makes an unnamed job for the child and gives the child a handle that can only assign to it.
- `setpgid(0, 0)` (also `setpgid(0, getpid())` and `setsid()`) puts the calling process into that job. The
  processes it starts from then on are members; ones started earlier are not. The group exists exactly while
  the job has members, so before the call `kill(-pid)` is `ESRCH`, and nothing has to be acknowledged.
- The group survives `execve()` and the leader's exit. The jobs have no kill-on-close or breakaway limit.
- Only the `fork()`ing process can address the group, as for [spawned groups](job_control.md#owned-spawn-cancellation-2026-11-01).

| `kill(-pid, sig)` on a live group | Result |
| --- | --- |
| signal 0 | 0 |
| `SIGKILL` | the job is terminated, all descendants included |
| `SIGTERM` | counted on the group's section; each member takes it by itself; 0 once counted |
| any other | `ENOSYS` |

**`SIGTERM` is counted, not passed down** (2026-12-06; before, it went from parent to child, which
missed a member whose parent had exited, children started before an `execve()`, and a child being created
at that moment). A group has one unnamed section holding a counter of the requests sent to it. The
section is made with the job, and every process a member starts gets a handle to it with its channel
(spawn bootstrap, `fork()` handshake, relaunch waiter, `execve()` successor), together with the count it
must not take. A member's receiver looks at the counter whenever it looks at its channel, every 100 ms
while in a group (1 s otherwise: nothing wakes it), and a new count is a `SIGTERM` request on its own
channel word, handled by its own mask and disposition. Each member decides for itself, so a member that
ignores or blocks the signal does not stop its children from getting it, and no parent has to be alive.
A process that starts a group of its own (`setpgid(0, 0)`, `POSIX_SPAWN_SETPGROUP`) leaves its parent's.
Success means the request is counted, not that any member took it or the group ended; `SIGKILL` is the
way to end a whole group:

- native programs, and everything below them, have no receiver (a group of nothing else is still told 0);
- a request counted while a process is starting is taken or not by when the process read the count, as
  for a concurrent `fork()` on Linux;
- a member takes it up to 100 ms after it is counted; the delay applies to all, the leader included.

No group results for: a `posix_spawn()` child without `POSIX_SPAWN_SETPGROUP` that calls `setpgid()` itself, a
program that calls it only after `execve()`, a parent's `setpgid(child, ...)` (`ENOTSUP`), joining another
process's group, and a `fork()` made while 64 children or their groups are still live. In these cases
`setpgid()` behaves as before.

## Implementation order

Each step lands with tests on Windows x64 and arm64.

1. Prerequisites.
2. Channel, claim and `kill(child, SIGTERM)` with default and ignored dispositions: status seen by `waitpid()`
   and `SIGCHLD`, native and hinted-native children, exited child, startup grace.
3. Blocked requests and caught handlers: coalescing, concurrent senders, all-blocked then unblock,
   `siginfo`, compute loop, sleeping thread, `fork()` child.
4. Wait table, including delivery between mask installation and wait, and a full child table.
5. `execve()` forwarding.

Step 2 also measures startup time, thread and handle counts on process-heavy shell and `configure` runs,
comparing pump reuse with a dedicated receiver, and checks that fd snapshots and handle inheritance are unchanged.

## Measured cost of the channel

Windows 11/x64, i7-8700, debug build, 5 rounds of 100, against the same build with channel creation disabled:
`posix_spawn()` of a relaunching program plus `waitpid()` took 32.7-32.9 ms (32.7-32.8 ms without),
`fork()` plus `waitpid()` 15.4-15.6 ms (15.3-15.4 ms without). The parent's handle count stayed flat at 67 over
500 children of each kind. Each claimed child adds one thread; the parent holds two handles and one 4 KiB
view per unreaped child.

Shell workloads (2026-12-05, same machine and method of comparison): mksh and Toybox from the debug build, five
alternating rounds, median per iteration. The configure-like step writes a source file, probes it with `sed`,
`grep`, `cat | tr | head`, `test`, a subshell and `rm`.

| Step (iterations per round) | Channel | Without | Difference |
| --- | --- | --- | --- |
| external command (200) | 33.26 ms | 33.11 ms | 0.15 ms |
| subshell (200) | 15.18 ms | 15.09 ms | 0.09 ms |
| two-process pipeline (100) | 33.41 ms | 33.36 ms | 0.05 ms |
| configure-like (50) | 203.07 ms | 202.17 ms | 0.90 ms |

All are below 1%, and some round ranges of the two builds overlap. With 21 background children, each child program
had one more thread and two more handles, and the shell held two more handles per child (188 against 146 in total).
A dedicated receiver was not compared with reusing the pump.

Upstream `configure` with a compiler (2026-12-07, same machine, `main` at `716bfc57`, group and relaunch changes
included): `crt-port-build.py --use-crt-shell --configure-only` ran the unchanged zlib 1.3.1 and FreeType 2.14.3
scripts under the CRT `mksh`, every probe compiled with `crt-cc`. The whole rootfs was built twice, with and
without channel creation, and the two were swapped between runs (five alternating rounds, time of the
`configure` step as the tool reports it):

| Port | Channel | Without | Difference |
| --- | --- | --- | --- |
| zlib | 5.20 s (5.20-5.20) | 5.20 s (5.20-5.20) | below the 0.1 s resolution |
| FreeType | 60.30 s (60.20-60.40) | 60.00 s (60.00-60.20) | 0.3 s, 0.5% |

The `checking` output was identical in both builds. The tool prints tenths of a second, so zlib cannot show a
difference smaller than that; FreeType's ranges touch at 60.20 s in one run of each. The clock is dominated by
the compiler, as expected. The other upstream sources were not fetched (expat and PCRE2 are not in the local
tree), so no other `configure` script was measured.

## Later

- Other catchable signals, arbitrary PIDs.

## Toybox `timeout` (SIG-05)

Enabled. `crt_mksh_rootfs_timeout_runs` checks the command's own status, the deadline (124), `--preserve-status`
(143, and 7 from a handler), the `-k` escalation (137) and a shell whose child must end with it. Only `SIGTERM`
and `SIGKILL` can be delivered: with `-s` naming another signal the command runs to its end and `timeout` still
reports 124. A native command likewise ignores the default `SIGTERM`; use `-k` or `-s KILL`.
