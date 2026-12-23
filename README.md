# MutexPolicy

A kernel-level mutex for Linux where the kernel provides the mechanism and a userspace daemon decides the policy.


## What it does

Processes lock and unlock mutexes through new system calls. If a mutex is taken, the caller sleeps in the mutex's queue.

When the owner releases a mutex and other processes are waiting, the kernel does not pick the next owner itself. It wakes a userspace daemon, which chooses according to its policy (FIFO, priority, aging) and grants the mutex to the chosen process.

The policy can be changed by restarting the daemon, with no kernel rebuild:

sh
./mtxd --policy=fifo
./mtxd --policy=prio


## How it works

### System calls

Syscall	Called by	Purpose
mtxopen(name) / mtxclose(md)	any process	open / close a mutex, returns a descriptor (like file descriptors)
mtxlock(md) / mtxunlock(md)	any process	take / release the mutex
mtxlist(buf, max)	daemon	sleep until a decision is needed, then get the list of waiters
mtxgrant(id, ticket)	daemon	give the mutex to a specific waiter and wake it up

### Mutex states

FREE: nobody holds it. mtxlock takes it immediately, without the daemon.
HELD: one owner. Other callers sleep in the queue.
PENDING_GRANT: released while processes are waiting. Nobody owns it until the daemon decides. New callers join the queue instead of taking it.

The daemon is involved only in the last case, when there is an actual choice to make.

### Robustness

If the owner dies, its mutexes are released automatically.
If a waiting process is killed, it leaves the queue (-EINTR).
If the daemon dies, the kernel falls back to FIFO until a new daemon starts.

Why a daemon? It is slower than a normal mutex (futex), but the policy can be changed at runtime, can use information the kernel does not have, and a bug in it crashes only the daemon, not the kernel.

### Structure
```
mutexpolicy/
├── kernel-patch/        diff against a clean Linux tree (new syscalls, kernel/mtx/)
├── include/mtx.h        structures shared between kernel and userspace
├── lib/                 libmtx: wrappers around the syscalls
├── daemon/              mtxd and the policies (fifo, prio, aging)
├── tests/               one program per scenario + stress test
├── scripts/             build kernel, build rootfs, run QEMU, run tests
└── Makefile
```

### Running

The kernel runs inside QEMU.

sh
./scripts/build-kernel.sh /path/to/linux
make
./scripts/build-rootfs.sh
./scripts/run-qemu.sh

# inside the VM
./mtxd --policy=fifo &
./run-tests.sh
