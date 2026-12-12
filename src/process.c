#include "syscontrol.h"

static syscontrol_process_t process_table[SYSCTRL_MAX_PROCESSES];

void process_table_init(void) {
	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++) {
		process_table[i].pid = 0;
		process_table[i].ppid = 0;
		process_table[i].state = SYSCTRL_PROCESS_UNUSED;
		process_table[i].credit = 0;
		process_table[i].cpu_time = 0;
		process_table[i].child_cont = 0;
		process_table[i].privilege_level = LV_GETTING;
	}

	process_table[0].pid = 1;
	process_table[0].state = SYSCTRL_PROCESS_RUNNING;
	process_table[0].credit = 100;
	process_table[0].privilege_level = LV_HIGHEST;
}

syscontrol_process_t* process_at(uint32_t index) {
	if (index >= SYSCTRL_MAX_PROCESSES)
		return 0;
	return &process_table[index];
}

syscontrol_process_t* process_find(pid_t pid) {
	if (pid <= 0)
		return 0;
	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++)
		if (process_table[i].pid == pid)
			return &process_table[i];
	return 0;
}

int process_register(const syscontrol_register_request_t* request) {
	if (!request || request->pid <= 0 || request->ppid < 0 ||
		request->pid == request->ppid || request->child_cont > 1 ||
		request->privilege_level > LV_GETTING)
		return -EINVAL;

	syscontrol_process_t* existing = process_find(request->pid);
	if (existing) {
		if (request->pid != 1)
			return -EEXIST;
		int rc = process_set_credit(request->pid, request->credit);
		if (rc < 0)
			return rc;
		existing->ppid = request->ppid;
		existing->state = SYSCTRL_PROCESS_RUNNING;
		existing->cpu_time = request->cpu_time;
		existing->child_cont = request->child_cont;
		existing->privilege_level = request->privilege_level;
		return 0;
	}

	if (request->ppid > 0 && !process_find(request->ppid))
		return -ESRCH;

	syscontrol_process_t* slot = 0;
	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++) {
		if (process_table[i].pid == 0) {
			slot = &process_table[i];
			break;
		}
	}
	if (!slot)
		return -EAGAIN;

	slot->pid = request->pid;
	slot->ppid = request->ppid;
	slot->state = SYSCTRL_PROCESS_READY;
	slot->credit = request->credit;
	slot->cpu_time = request->cpu_time;
	slot->child_cont = request->child_cont;
	slot->privilege_level = request->privilege_level;
	int rc = (int)syscall(SYS_SET_CREDIT, (long)request->pid,
						  (long)request->credit, 0, 0, 0, 0);
	if (rc < 0) {
		slot->pid = 0;
		slot->state = SYSCTRL_PROCESS_UNUSED;
		return rc;
	}
	return 0;
}

int process_update(const syscontrol_update_request_t* request) {
	if (!request || request->child_cont > 1 ||
		request->state < SYSCTRL_PROCESS_READY ||
		request->state > SYSCTRL_PROCESS_BLOCKED)
		return -EINVAL;
	syscontrol_process_t* process = process_find(request->pid);
	if (!process || process->state >= SYSCTRL_PROCESS_TERMINATING)
		return -ESRCH;
	if (request->cpu_time < process->cpu_time)
		return -EINVAL;
	process->cpu_time = request->cpu_time;
	process->child_cont = request->child_cont;
	process->state = request->state;
	return 0;
}

int process_set_credit(pid_t pid, int credit) {
	syscontrol_process_t* process = process_find(pid);
	if (!process || process->state == SYSCTRL_PROCESS_TERMINATED)
		return -ESRCH;
	int rc = (int)syscall(SYS_SET_CREDIT, (long)pid, (long)credit,
						  0, 0, 0, 0);
	if (rc < 0)
		return rc;
	process->credit = credit;
	return 0;
}

int process_abort(pid_t pid) {
	syscontrol_process_t* process = process_find(pid);
	if (!process)
		return -ESRCH;
	if (process->state == SYSCTRL_PROCESS_TERMINATED)
		return 0;

	syscontrol_process_state_t previous_state = process->state;
	process->state = SYSCTRL_PROCESS_TERMINATING;
	int rc = (int)syscall(SYS_THREAD_ABORT, (long)pid, 0, 0, 0, 0, 0);
	if (rc < 0) {
		process->state = previous_state;
		return rc;
	}
	process->state = SYSCTRL_PROCESS_TERMINATED;
	return 0;
}

int process_reap(pid_t pid) {
	syscontrol_process_t* process = process_find(pid);
	if (!process)
		return -ESRCH;
	if (process->state != SYSCTRL_PROCESS_TERMINATED)
		return -EBUSY;

	int rc = (int)syscall(SYS_PCB_FREE, (long)pid, 0, 0, 0, 0, 0);
	if (rc < 0)
		return rc;

	process->pid = 0;
	process->ppid = 0;
	process->state = SYSCTRL_PROCESS_UNUSED;
	process->credit = 0;
	process->cpu_time = 0;
	process->child_cont = 0;
	process->privilege_level = LV_GETTING;
	service_forget_process(pid);
	return 0;
}

int process_abort_and_reap(pid_t pid) {
	int rc = process_abort(pid);
	return rc < 0 ? rc : process_reap(pid);
}
