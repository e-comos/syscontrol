#include "syscontrol.h"

typedef struct {
	uint32_t service_id;
	pid_t provider_pid;
} service_entry_t;

static service_entry_t service_table[SYSCTRL_MAX_SERVICES];

int service_register(uint32_t service_id, pid_t provider_pid) {
	if (service_id == 0 || provider_pid <= 0)
		return -EINVAL;

	for (uint32_t i = 0; i < SYSCTRL_MAX_SERVICES; i++) {
		if (service_table[i].service_id != service_id)
			continue;
		if (service_table[i].provider_pid == provider_pid)
			return 0;
		return -EEXIST;
	}

	for (uint32_t i = 0; i < SYSCTRL_MAX_SERVICES; i++) {
		if (service_table[i].service_id != 0)
			continue;
		service_table[i].service_id = service_id;
		service_table[i].provider_pid = provider_pid;
		return 0;
	}
	return -EAGAIN;
}

pid_t service_lookup(uint32_t service_id) {
	if (service_id == 0)
		return 0;
	for (uint32_t i = 0; i < SYSCTRL_MAX_SERVICES; i++)
		if (service_table[i].service_id == service_id)
			return service_table[i].provider_pid;
	return 0;
}

void service_forget_process(pid_t pid) {
	for (uint32_t i = 0; i < SYSCTRL_MAX_SERVICES; i++) {
		if (service_table[i].provider_pid != pid)
			continue;
		service_table[i].service_id = 0;
		service_table[i].provider_pid = 0;
	}
}
