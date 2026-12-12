#include "syscontrol.h"

int execute_process(pid_t pid) {
	syscontrol_process_t* process = process_find(pid);
	if (!process)
		return -ESRCH;
	pid_t manager_pid = service_lookup(SERVICE_PROCESS_MANAGER);
	if (pid == 1 || manager_pid <= 0 || pid == manager_pid)
		return -EPERM;

	uint32_t child_cont = process->child_cont;
	int rc = process_abort(pid);
	if (rc < 0)
		return rc;
	rc = handle_orphan_processes(pid, child_cont);
	if (rc < 0)
		return rc;
	return process_reap(pid);
}

int handle_violation(pid_t pid, int penalty) {
	if (penalty <= 0)
		return -EINVAL;
	syscontrol_process_t* process = process_find(pid);
	if (!process || process->state == SYSCTRL_PROCESS_TERMINATED)
		return -ESRCH;

	int64_t adjusted = (int64_t)process->credit - (int64_t)penalty;
	if (adjusted < INT32_MIN)
		adjusted = INT32_MIN;
	int new_credit = (int)adjusted;
	int rc = process_set_credit(pid, new_credit);
	if (rc < 0)
		return rc;
	if (new_credit < -19)
		return execute_process(pid);
	return 0;
}
