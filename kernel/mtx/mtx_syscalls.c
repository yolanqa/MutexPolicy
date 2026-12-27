// SPDX-License-Identifier: GPL-2.0
/*
 * MutexPolicy system calls.
 * For now there is only a test syscall that proves the whole path works.
 */
#include <linux/syscalls.h>
#include <linux/printk.h>
#include <linux/sched.h>

/*
 * SYSCALL_DEFINE0 creates a syscall with 0 arguments.
 * "current" is the process that made the call.
 * pr_info writes a message in the kernel log (read it with dmesg).
 */
SYSCALL_DEFINE0(mtx_hello)
{
	pr_info("mtx: hello from pid %d\n", current->pid);
	return 42;
}
