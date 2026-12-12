#include "syscontrol.h"
#include <assert.h>
#include <stdarg.h>

static int live[32];
static int terminated[32];
static int credits[32];

long syscall(long number, ...) {
	va_list args;
	va_start(args, number);
	long pid = va_arg(args, long);
	long value = va_arg(args, long);
	va_end(args);

	if (pid <= 0 || pid >= (long)(sizeof(live) / sizeof(live[0])))
		return -ESRCH;
	if (!live[pid])
		return -ESRCH;

	switch (number) {
	case SYS_SET_CREDIT:
		credits[pid] = (int)value;
		return 0;
	case SYS_THREAD_ABORT:
		terminated[pid] = 1;
		return 0;
	case SYS_PCB_FREE:
		if (!terminated[pid])
			return -EBUSY;
		live[pid] = 0;
		return 0;
	default:
		return -ENOSYS;
	}
}

static void register_process(pid_t pid, pid_t ppid, int credit,
							 uint64_t cpu_time, uint32_t child_cont,
							 uint32_t privilege_level) {
	syscontrol_register_request_t request = {
		pid, ppid, credit, cpu_time, child_cont, privilege_level
	};
	assert(process_register(&request) == 0);
}

int main(void) {
	process_table_init();
	for (int i = 1; i < (int)(sizeof(live) / sizeof(live[0])); i++)
		live[i] = 1;

	register_process(1, 0, 100, 0, 0, LV_HIGHEST);
	register_process(2, 1, 100, 0, 0, LV_HIGHEST);
	assert(service_register(SERVICE_PROCESS_MANAGER, 2) == 0);

	register_process(3, 1, 100, 0, 0, LV_GENERAL);
	register_process(4, 3, 100, 0, 0, LV_GENERAL);
	register_process(5, 3, 100, 0, 0, LV_GENERAL);
	register_process(6, 4, 100, 0, 0, LV_GENERAL);
	assert(execute_process(3) == 0);
	assert(!process_find(3));
	assert(!process_find(4));
	assert(!process_find(5));
	assert(!process_find(6));
	assert(!live[3] && !live[4] && !live[5] && !live[6]);

	register_process(7, 1, 100, 0, 0, LV_GENERAL);
	assert(handle_violation(7, 119) == 0);
	assert(process_find(7)->credit == -19);
	assert(live[7] && !terminated[7]);
	assert(handle_violation(7, 1) == 0);
	assert(!process_find(7));
	assert(!live[7] && terminated[7]);

	register_process(10, 1, 100, 0, 1, LV_GENERAL);
	register_process(11, 10, 100, 10, 0, LV_GENERAL);
	register_process(12, 10, 100, 30, 0, LV_GENERAL);
	register_process(13, 11, 100, 0, 0, LV_GENERAL);
	assert(execute_process(10) == 0);
	assert(!process_find(10));
	assert(!process_find(11));
	assert(!process_find(13));
	assert(!live[11] && !live[13]);
	assert(process_find(12) && process_find(12)->ppid == 1);
	assert(live[12] && !terminated[12]);
	assert(credits[7] == -20);
	return 0;
}
