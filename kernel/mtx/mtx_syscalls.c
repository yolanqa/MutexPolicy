// SPDX-License-Identifier: GPL-2.0
/*
 * MutexPolicy system calls.
 * For now there is only a test syscall that proves the whole path works.
 */
#include <linux/syscalls.h>
#include <linux/printk.h>
#include <linux/sched.h>
#include <linux/errno.h>
#include <linux/uaccess.h>
#include "mtx_internal.h"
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



/*open (or create) the mutex called uname returns a descriptor md*/
SYSCALL_DEFINE1(mtxopen, const char __user *, uname){
	char name[MTX_NAME_LEN];
	struct kmutex *m;
	long len;
	int md;

	len = strncpy_from_user(name, uname, MTX_NAME_LEN);
	if (len < 0)
		return -EFAULT; /* bad pointer from userspace */

	if (len == 0)
		return -EINVAL; /* empty name */

	if (len == MTX_NAME_LEN)
		return -ENAMETOOLONG; /* no room for the final '\0' */

	m = mtx_find_or_create(name);

	if (!m)
		return -ENOMEM;

	md = mtx_fd_alloc(current, m);
	
	if (md < 0)
		mtx_put(m); /* no free slot: give the reference back */
	
	return md;
}



/*close descriptor md releases the mutex first if we hold it*/
SYSCALL_DEFINE1(mtxclose, int, md){
	struct kmutex *m = mtx_fd_get(current, md);

	if (!m)
		return -EBADF;
	
	mtx_do_unlock(m); /* -EPERM if we did not hold it: that is fine here */
	mtx_fd_release(current, md);
	mtx_put(m);
	return 0;
}



SYSCALL_DEFINE1(mtxlock, int, md){
	struct kmutex *m = mtx_fd_get(current, md);

	if (!m)
		return -EBADF;

	return mtx_do_lock(m);
}


SYSCALL_DEFINE1(mtxunlock, int, md){
	struct kmutex *m = mtx_fd_get(current, md);

	if (!m)
		return -EBADF;

	return mtx_do_unlock(m);
}


/* Daemon only: wait for a decision, get the waiting queues. */
SYSCALL_DEFINE2(mtxlist, struct mtx_info __user *, ubuf, unsigned int, max){
	if (max == 0 || max > MTX_MAX_LIST)
		return -EINVAL;

	return mtx_do_list(ubuf, max);
}


/* Daemon only: give mutex id to the waiter with this ticket. */
SYSCALL_DEFINE2(mtxgrant, int, id, u64, ticket){
	
	if (current != READ_ONCE(mtx_daemon))
		return -EPERM;

	return mtx_do_grant(id, ticket);
}
