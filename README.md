# SysControl

SysControl is a freestanding C process-management service for E-comOS. It uses
the SLFD synchronous IPC wrappers and does not depend on POSIX libraries.

## Modules

- `include/syscontrol.h` defines the process table, request payloads, and IPC
  message identifiers.
- `src/main.c` owns the receive/dispatch/reply loop.
- `src/process.c` manages process records and invokes the kernel primitives
  `SYS_THREAD_ABORT`, `SYS_PCB_FREE`, and `SYS_SET_CREDIT`.
- `src/orphan.c` applies the configured child-inheritance policy and reaps
  terminated descendants.
- `src/credit.c` applies violation penalties and requests termination below
  the credit threshold.
- `src/service.c` registers service identifiers and resolves them to provider
  PIDs.

## IPC protocol

Clients send requests with `ipc_send_msg()` and receive a `MSG_SYS_REPLY`
containing `{ int32_t status; int32_t value; }`. A zero status indicates
success; failures use the negative SLFD error values. The kernel stamps the
sender PID into `ipc_message_t.source`.

The init service must register PID 1 as the highest-privilege process before
registering processes or sending privileged requests. A process registration
request contains its PID, parent PID, initial credit, CPU time, child-continuation
flag, and privilege level. A highest-privilege process registers service
identifiers and provider PIDs with `MSG_SYS_SERVICE_REGISTER`.

`MSG_SYS_UPDATE` lets a process update its own state and `child_cont` flag;
only a highest-privilege reporter may update CPU-time accounting.
`MSG_SYS_KILL` is allowed for the caller's own PID or a highest-privilege caller.
`MSG_SYS_VIOLATION` is restricted to a highest-privilege reporter.

## Kernel integration

Kernel syscall IDs 200-202 are declared in the kernel and ECLib syscall headers:

- `SYS_SET_CREDIT` updates a live thread's scheduler credit.
- `SYS_PCB_FREE` releases only a terminated, non-current thread's kernel stack,
  PCB slot, and queued IPC messages.
- `SYS_THREAD_ABORT` marks a thread terminated and switches away if it aborts
  the current thread. It does not free memory or enforce process policy.

SysControl decides when to abort and reap. The current kernel has no per-thread
page-table ownership metadata, so `SYS_PCB_FREE` cannot reclaim user mappings.

## Build

With the E-comOS cross compiler and ECLib headers installed:

```sh
make CC=x86_64-elf-gcc
```

The target builds freestanding object files. The init service or another
user-space launcher must link these objects and call `syscontrol_main()`.
