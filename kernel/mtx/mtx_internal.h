#ifndef _MTX_INTERNAL_H
#define _MTX_INTERNAL_H

#include <linux/types.h>
#include <linux/list.h>
#include <linux/spinlock.h>
#include <linux/mutex.h>
#include <linux/sched.h>
#include <linux/wait.h>
#include <linux/atomic.h>
#include <uapi/linux/mtx.h>

#define MTX_MAX_FD 16 /*how many mtexes one process can have open*/


enum kstate { MTX_FREE, MTX_HELD, MTX_PENDING_GRANT }; 

/*one mutex - created on mtxopen(name)*/
struct kmutex{
	int id;
	char name[32];
	enum kstate state;
	struct task_struct *owner;
	struct list_head waiters;
	spinlock_t lock;
	int refcount;
	struct list_head global_node;
};

struct mtx_waiter{
	struct list_head node;
	bool granted;
	u64 in_time;
	struct task_struct *task;
	u64 ticket;
};

struct mtx_files{
	struct kmutex *slots[MTX_MAX_FD];
};


extern struct list_head mtx_all;   /*all mutexes*/
extern struct mutex mtx_table_lock;  /*mutex for this list*/
extern struct task_struct *mtx_daemon;  
extern wait_queue_head_t mtx_daemon_wq; /*where does the daemon sleep when he has nothing to do*/
extern atomic_t mtx_pending_count; 


/*menu for later*/

/*mtx_fd.c*/
int mtx_fd_alloc(struct task_struct *t, struct kmutex *m);
struct kmutex *mtx_fd_get(struct task_struct *t, int md);
struct kmutex *mtx_fd_release(struct task_struct *t, int md);


/*mtx_core.c*/
struct kmutex *mtx_find_or_create(const char* name);
void mtx_put(struct kmutex *m);
long mtx_do_lock(struct kmutex *m);
long mtx_do_unlock(struct kmutex *m);
long mtx_do_grant(int id, u64 ticket);


/*mtx_daemon.c*/

long mtx_do_list(struct mtx_info __user *ubuf, unsigned int max);


#endif
