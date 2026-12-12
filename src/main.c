#include "syscontrol.h"
#include <string.h>

static int is_highest_privilege(pid_t pid) {
	syscontrol_process_t* process = process_find(pid);
	return process && process->privilege_level == LV_HIGHEST;
}

static int handle_request(const ipc_message_t* message, int* value) {
	if (!message || !value || message->source == 0)
		return -EINVAL;
	*value = 0;

	switch (message->type) {
	case MSG_SYS_REGISTER: {
		if (message->size != sizeof(syscontrol_register_request_t))
			return -EINVAL;
		if (!is_highest_privilege((pid_t)message->source))
			return -EPERM;
		syscontrol_register_request_t request;
		memcpy(&request, message->data, sizeof(request));
		int rc = process_register(&request);
		if (rc == 0)
			*value = request.pid;
		return rc;
	}
	case MSG_SYS_UPDATE: {
		if (message->size != sizeof(syscontrol_update_request_t))
			return -EINVAL;
		syscontrol_update_request_t request;
		memcpy(&request, message->data, sizeof(request));
		if (request.pid != (pid_t)message->source &&
			!is_highest_privilege((pid_t)message->source))
			return -EPERM;
		syscontrol_process_t* process = process_find(request.pid);
		if (!process)
			return -ESRCH;
		if (request.pid == (pid_t)message->source &&
			request.cpu_time != process->cpu_time)
			return -EPERM;
		return process_update(&request);
	}
	case MSG_SYS_SERVICE_REGISTER: {
		if (message->size != sizeof(syscontrol_service_register_request_t))
			return -EINVAL;
		if (!is_highest_privilege((pid_t)message->source))
			return -EPERM;
		syscontrol_service_register_request_t request;
		memcpy(&request, message->data, sizeof(request));
		if (!process_find(request.provider_pid))
			return -EPERM;
		return service_register(request.service_id, request.provider_pid);
	}
	case MSG_SYS_LOOKUP: {
		if (message->size != sizeof(syscontrol_lookup_request_t))
			return -EINVAL;
		syscontrol_lookup_request_t request;
		memcpy(&request, message->data, sizeof(request));
		pid_t provider = service_lookup(request.service_id);
		if (provider == 0)
			return -ENOENT;
		*value = provider;
		return 0;
	}
	case MSG_SYS_KILL: {
		if (message->size != sizeof(syscontrol_pid_request_t))
			return -EINVAL;
		syscontrol_pid_request_t request;
		memcpy(&request, message->data, sizeof(request));
		if (request.pid != (pid_t)message->source &&
			!is_highest_privilege((pid_t)message->source))
			return -EPERM;
		return execute_process(request.pid);
	}
	case MSG_SYS_VIOLATION: {
		if (message->size != sizeof(syscontrol_violation_request_t))
			return -EINVAL;
		if (!is_highest_privilege((pid_t)message->source))
			return -EPERM;
		syscontrol_violation_request_t request;
		memcpy(&request, message->data, sizeof(request));
		return handle_violation(request.pid, request.penalty);
	}
	default:
		return -ENOSYS;
	}
}

int syscontrol_main(void) {
	process_table_init();
	for (;;) {
		ipc_message_t message;
		int rc = ipc_receive_msg(&message, -1);
		if (rc < 0)
			return rc;

		int value = 0;
		syscontrol_reply_t reply;
		reply.status = handle_request(&message, &value);
		reply.value = value;
		rc = ipc_send_msg(MSG_SYS_REPLY, message.sequence, message.source,
						  sizeof(reply), &reply);
		if (rc < 0)
			return rc;
	}
}
