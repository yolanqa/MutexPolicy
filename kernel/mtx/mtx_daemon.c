#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/timekeeping.h>
#include "mtx_internal.h"
#include <linux/pid.h>


static DEFINE_SPINLOCK(mtx_daemon_reg_lock); /*protects the registration*/
/*the first caller becomes the daemon anyone else gets -EBUSY*/


static long mtx_check_daemon(void){
	long ret = 0;
	spin_lock(&mtx_daemon_reg_lock);
	if (!mtx_daemon)
		WRITE_ONCE(mtx_daemon, current);
	else if (mtx_daemon != current)
		ret = -EBUSY;
	spin_unlock(&mtx_daemon_reg_lock);
	return ret;
}



long mtx_do_list(struct mtx_info __user *ubuf, unsigned int max){
	struct mtx_info *buf;
	struct kmutex *m;
	struct mtx_waiter *w;
	u64 now;
	long n = 0, ret;

	ret = mtx_check_daemon();

	if (ret)
		return ret;

/*sleep while there is nothing to decide mtx_release_locked - wake up*/

	if (wait_event_interruptible(mtx_daemon_wq, atomic_read(&mtx_pending_count) > 0))
		return -EINTR;

	buf = kcalloc(max, sizeof(*buf), GFP_KERNEL);

	if (!buf)
		return -ENOMEM;

	now = ktime_get_ns();
	mutex_lock(&mtx_table_lock);
	list_for_each_entry(m, &mtx_all, global_node) {
	
		if (n >= max)
			break;

		spin_lock(&m->lock);

		if (m->state == MTX_PENDING_GRANT) {
			struct mtx_info *mi = &buf[n];
			mi->id = m->id;

			list_for_each_entry(w, &m->waiters, node) {
				struct mtx_waiter_info *wi;
				if (mi->nr_waiters >= MTX_MAX_WAITERS)
					break;
				wi = &mi->waiters[mi->nr_waiters++];
				wi->ticket = w->ticket;
				wi->pid = task_pid_nr(w->task);
				wi->nice = task_nice(w->task);
				wi->wait_ns = now - w->in_time;
			}

			n++;
		}

		spin_unlock(&m->lock);
	}

	mutex_unlock(&mtx_table_lock);

	if (copy_to_user(ubuf, buf, n * sizeof(*buf)))
		n = -EFAULT;

	kfree(buf);
	return n;
}
