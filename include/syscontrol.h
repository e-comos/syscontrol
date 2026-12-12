#ifndef SYSCONTROL_H
#define SYSCONTROL_H

#include <slfd.h>
#include <syscall.h>

#define SYSCTRL_MAX_PROCESSES 256u
#define SYSCTRL_MAX_SERVICES 32u

#define MSG_SYS_REGISTER 0x2200u
#define MSG_SYS_LOOKUP 0x2201u
#define MSG_SYS_KILL 0x2202u
#define MSG_SYS_VIOLATION 0x2203u
#define MSG_SYS_UPDATE 0x2204u
#define MSG_SYS_SERVICE_REGISTER 0x2205u
#define MSG_SYS_REPLY 0x22FFu

typedef enum {
	SYSCTRL_PROCESS_UNUSED = 0,
	SYSCTRL_PROCESS_READY,
	SYSCTRL_PROCESS_RUNNING,
	SYSCTRL_PROCESS_BLOCKED,
	SYSCTRL_PROCESS_TERMINATING,
	SYSCTRL_PROCESS_TERMINATED
} syscontrol_process_state_t;

typedef struct {
	pid_t pid;
	pid_t ppid;
	syscontrol_process_state_t state;
	int credit;
	uint64_t cpu_time;
	uint32_t child_cont;
	uint32_t privilege_level;
} syscontrol_process_t;

typedef struct {
	pid_t pid;
	pid_t ppid;
	int credit;
	uint64_t cpu_time;
	uint32_t child_cont;
	uint32_t privilege_level;
} syscontrol_register_request_t;

typedef struct {
	pid_t pid;
	syscontrol_process_state_t state;
	uint64_t cpu_time;
	uint32_t child_cont;
} syscontrol_update_request_t;

typedef struct {
	pid_t pid;
} syscontrol_pid_request_t;

typedef struct {
	uint32_t service_id;
} syscontrol_lookup_request_t;

typedef struct {
	uint32_t service_id;
	pid_t provider_pid;
} syscontrol_service_register_request_t;

typedef struct {
	pid_t pid;
	int penalty;
} syscontrol_violation_request_t;

typedef struct {
	int32_t status;
	int32_t value;
} syscontrol_reply_t;

void process_table_init(void);
syscontrol_process_t* process_at(uint32_t index);
syscontrol_process_t* process_find(pid_t pid);
int process_register(const syscontrol_register_request_t* request);
int process_update(const syscontrol_update_request_t* request);
int process_set_credit(pid_t pid, int credit);
int process_abort(pid_t pid);
int process_reap(pid_t pid);
int process_abort_and_reap(pid_t pid);

int handle_orphan_processes(pid_t dead_pid, uint32_t child_cont);
int handle_violation(pid_t pid, int penalty);
int execute_process(pid_t pid);

int service_register(uint32_t service_id, pid_t provider_pid);
pid_t service_lookup(uint32_t service_id);
void service_forget_process(pid_t pid);

int syscontrol_main(void);

#endif
