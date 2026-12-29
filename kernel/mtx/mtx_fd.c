#include <linux/slab.h>
#include <linux/errno.h>
#include "mtx_internal.h"

int mtx_fd_alloc(struct task_struct *t, struct kmutex *m){
	int md;
	if(!t->mtx_files){
		t->mtx_files = kzalloc(sizeof(*t->mtx_files), GFP_KERNEL);
/*GFP_KERNEL = the process waits until is free;  GFP_ATOMIC = no wait, kzalloc with GFP_KERNEL is not for spinlock*/
		if(!t->mtx_files)
			return -ENOMEM;
	}


	for(md = 0; md<MTX_MAX_FD; md++){
		if(!t->mtx_files->slots[md]){
			t->mtx_files->slots[md] = m;
			return md;
		}
	}
	return -EMFILE;
}




struct kmutex *mtx_fd_get(struct task_struct *t, int md){
	if(md<0 || md>=MTX_MAX_FD || !t->mtx_files)
		return NULL;
	return t->mtx_files->slots[md];
}


struct kmutex *mtx_fd_release(struct task_struct *t, int md){
	struct kmutex *m = mtx_fd_get(t, md);
	if(m)
		t->mtx_files->slots[md] = NULL;
	return m;
}
