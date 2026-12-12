#include "syscontrol.h"

static int pid_in_path(pid_t pid, const pid_t* path, uint32_t depth) {
	for (uint32_t i = 0; i < depth; i++)
		if (path[i] == pid)
			return 1;
	return 0;
}

static int terminate_subtree(pid_t pid, pid_t* path, uint32_t depth) {
	if (depth >= SYSCTRL_MAX_PROCESSES || pid_in_path(pid, path, depth))
		return -ELOOP;

	syscontrol_process_t* process = process_find(pid);
	if (!process)
		return -ESRCH;
	path[depth] = pid;

	int rc = process_abort(pid);
	if (rc < 0)
		return rc;

	int first_error = 0;
	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++) {
		syscontrol_process_t* child = process_at(i);
		if (!child || child->pid <= 0 || child->ppid != pid)
			continue;
		pid_t child_pid = child->pid;
		rc = terminate_subtree(child_pid, path, depth + 1);
		if (rc < 0 && first_error == 0)
			first_error = rc;
	}

	if (first_error)
		return first_error;
	return process_reap(pid);
}

int handle_orphan_processes(pid_t dead_pid, uint32_t child_cont) {
	if (child_cont > 1)
		return -EINVAL;
	if (!process_find(dead_pid))
		return -ESRCH;

	pid_t inherited_pid = 0;
	uint64_t highest_cpu_time = 0;

	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++) {
		syscontrol_process_t* child = process_at(i);
		if (!child || child->pid <= 0 || child->ppid != dead_pid)
			continue;
		if (child_cont && (!inherited_pid ||
						   child->cpu_time > highest_cpu_time)) {
			inherited_pid = child->pid;
			highest_cpu_time = child->cpu_time;
		}
	}

	if (child_cont && inherited_pid) {
		syscontrol_process_t* inherited = process_find(inherited_pid);
		if (!inherited)
			return -ESRCH;
		inherited->ppid = 1;
	}

	pid_t path[SYSCTRL_MAX_PROCESSES];
	int first_error = 0;
	for (uint32_t i = 0; i < SYSCTRL_MAX_PROCESSES; i++) {
		syscontrol_process_t* child = process_at(i);
		if (!child || child->pid <= 0 || child->ppid != dead_pid ||
			child->pid == inherited_pid)
			continue;
		pid_t child_pid = child->pid;
		int rc = terminate_subtree(child_pid, path, 0);
		if (rc < 0 && first_error == 0)
			first_error = rc;
	}
	return first_error;
}
