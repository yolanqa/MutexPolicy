#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
 

int main(void){

	long ret = syscall(470);
	printf("mtx hello %ld\n", ret);
	return 0;
}

