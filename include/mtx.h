#ifndef _UAPI_LINUX_MTX_H
#define _UAPI_LINUX_MTX_H
#include <linux/types.h>

#define MTX_NAME_LEN 32 /*max length for a mutex name*/
#define MTX_MAX_WAITERS 16 /* max list for the daemon (the list of waiting processes can be longer in kernel)*/
#define MTX_MAX_LIST 64 /*max mutexes */

struct mtx_waiter_info{
	__u64 ticket;
	__s32 pid;
	__s32 nice; /* represents how "nice" the process is - allows other processes to go first*/ 
	__u64 wait_ns;
};

/*mutex that needs decision*/
struct mtx_info{
	__s32 id;
	__u32 nr_waiters;
	struct mtx_waiter_info waiters[MTX_MAX_WAITERS]; /* who waits*/

};
#endif
