savedcmd_kernel/mtx/built-in.a := rm -f kernel/mtx/built-in.a;  printf "kernel/mtx/%s " mtx_syscalls.o mtx_fd.o mtx_core.o mtx_daemon.o | xargs ar cDPrST kernel/mtx/built-in.a
