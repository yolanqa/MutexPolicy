#include <linux/slab.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/sched/signal.h>
#include <linux/timekeeping.h>
#include "mtx_internal.h"


LIST_HEAD(mtx_all); /*every mutex in the system*/
DEFINE_MUTEX(mtx_table_lock); /*protects mtx_all, ids, refcounts*/
struct task_struct *mtx_daemon; /*registered daemon or null*/
DECLARE_WAIT_QUEUE_HEAD(mtx_daemon_wq); /*where the daemon sleeps*/
atomic_t mtx_pending_count = ATOMIC_INIT(0); /*mutexes in PENDING_GRANT*/
static int mtx_next_id; /*protected by mtx_table_lock*/
static atomic64_t mtx_next_ticket = ATOMIC64_INIT(0); /*never repeats*/




struct kmutex *mtx_find_or_create(const char *name){
	struct kmutex *m;
	mutex_lock(&mtx_table_lock);  /*lock the list so the same name is never created twice*/
	list_for_each_entry(m, &mtx_all, global_node) {
		if (strcmp(m->name, name) == 0)
			goto found;
	}
	m = kzalloc(sizeof(*m), GFP_KERNEL);


	if (!m) {
		mutex_unlock(&mtx_table_lock);
		return NULL;
	}


	strscpy(m->name, name, MTX_NAME_LEN);
	m->id = mtx_next_id++;
	m->state = MTX_FREE;
	spin_lock_init(&m->lock);
	INIT_LIST_HEAD(&m->waiters);
	list_add_tail(&m->global_node, &mtx_all);
found:
	m->refcount++;
	mutex_unlock(&mtx_table_lock);
	return m;
}


void mtx_put(struct kmutex *m){
	bool unused;

	mutex_lock(&mtx_table_lock);
	m->refcount--;
	spin_lock(&m->lock);
	unused = m->refcount == 0 && m->state == MTX_FREE && list_empty(&m->waiters);

	spin_unlock(&m->lock);
	if(unused)
		list_del(&m->global_node);
	mutex_unlock(&mtx_table_lock);
	
	if(unused)
		kfree(m);

}


static void mtx_grant_locked(struct kmutex *m, struct mtx_waiter *w){
	
	struct task_struct *t = w->task;
	list_del(&w->node);
	m->owner = t;
	m->state = MTX_HELD;
	w->granted = true;
	wake_up_process(t);
}


static void mtx_release_locked(struct kmutex *m){
	m->owner = NULL;

	if(list_empty(&m->waiters)){
		m->state = MTX_FREE;
	}else if(READ_ONCE(mtx_daemon)){
		m->state = MTX_PENDING_GRANT;
		atomic_inc(&mtx_pending_count);
		wake_up_interruptible(&mtx_daemon_wq);
	}else{
		mtx_grant_locked(m, list_first_entry(&m->waiters, struct mtx_waiter, node));
	}
}



long mtx_do_lock(struct kmutex *m){

	struct mtx_waiter w = {.task =  current};
	spin_lock(&m->lock);
	
	if(m->owner == current){
		spin_unlock(&m->lock);
		return -EDEADLK;
	}

	if(current == READ_ONCE(mtx_daemon)){
		spin_unlock(&m->lock);
		return -EPERM;
	}
	
	if(m->state == MTX_FREE && list_empty(&m->waiters)){
		m->owner = current;
		m->state = MTX_HELD;
		spin_unlock(&m->lock);
		return 0;
	}



	w.ticket = atomic64_inc_return(&mtx_next_ticket);
	w.in_time = ktime_get_ns();
	list_add_tail(&w.node, &m->waiters);

	

	for(;;){
	
		set_current_state(TASK_INTERRUPTIBLE);
		
		if(w.granted)
			break;
		if(signal_pending(current)){
		
			list_del(&w.node);
	
			if(m->state == MTX_PENDING_GRANT && list_empty(&m->waiters)){
				m->state =  MTX_FREE;
				atomic_dec(&mtx_pending_count);
			}

			spin_unlock(&m->lock);
			__set_current_state(TASK_RUNNING);
			return -EINTR;

		}

		spin_unlock(&m->lock);
		schedule();
		spin_lock(&m->lock);
	}
	__set_current_state(TASK_RUNNING);
	spin_unlock(&m->lock);
	return 0;
}



long mtx_do_unlock(struct kmutex *m){
	spin_lock(&m->lock);

	if (m->owner != current) {
		spin_unlock(&m->lock);
		return -EPERM;
	}

	mtx_release_locked(m);
	spin_unlock(&m->lock);
	
	return 0;}



long mtx_do_grant(int id, u64 ticket){
	struct kmutex *m;
	struct mtx_waiter *w;
	long ret = -EINVAL;

	mutex_lock(&mtx_table_lock);

	list_for_each_entry(m, &mtx_all, global_node) {
		if(m->id != id)
			continue;

		spin_lock(&m->lock);

		if (m->state == MTX_PENDING_GRANT) {
			list_for_each_entry(w, &m->waiters, node) {
				if (w->ticket == ticket) {

					mtx_grant_locked(m, w);
					atomic_dec(&mtx_pending_count);
					ret = 0;
					break;
				}
			}
		}
		spin_unlock(&m->lock);
		break;
	}
	mutex_unlock(&mtx_table_lock);
	return ret;
}
