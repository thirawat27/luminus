#define _GNU_SOURCE
#include "programs/trust.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_security_context_v1.h>
#include <wlr/util/log.h>

#include "base/run.h"
#include "base/server.h"
#include "settings/settings.h"

#ifndef SO_PEERPIDFD
#define SO_PEERPIDFD 77 // of Linux 6.5
#endif

struct friend {
	struct wl_client *client;
	struct wl_list link; // parts.friends or parts.started
	struct wl_listener destroy;
};

// A program that was started as a trusted one. All that it starts belongs to the session that it leads, and nobody else can
// join that.
struct leader {
	pid_t number;
	struct wl_list link; // leaders
};

static struct {
	struct server *server;
	struct wl_event_source *source; // NULL when nobody can come any more
	int socket;
	struct wl_list friends; // the programs of the desktop
	struct wl_list started; // those that stand behind "trusted" in the settings
	struct wl_listener created;
	struct wlr_security_context_manager_v1 *sandboxes;
} parts;

static struct wl_list leaders = {&leaders, &leaders};

// What not everybody is offered. The rest is for all.
static const struct {
	const char *name;
	enum {
		FOR_FREE, // for all but those in a sandbox
		FOR_DESKTOP, // the same, but with a desktop only for its own programs
		FOR_TRUSTED,
	} who;
} guards[] = {
	// They see the screen.
	{"zwlr_screencopy_manager_v1", FOR_TRUSTED},
	{"ext_output_image_capture_source_manager_v1", FOR_TRUSTED},
	{"ext_foreign_toplevel_image_capture_source_manager_v1", FOR_TRUSTED},
	{"ext_image_copy_capture_manager_v1", FOR_TRUSTED},
	{"zwlr_export_dmabuf_manager_v1", FOR_TRUSTED},
	// They type and click.
	{"zwp_virtual_keyboard_manager_v1", FOR_TRUSTED},
	{"zwlr_virtual_pointer_manager_v1", FOR_TRUSTED},
	// It hears every key.
	{"zwp_input_method_manager_v2", FOR_TRUSTED},
	{"zwlr_gamma_control_manager_v1", FOR_DESKTOP},
	{"wp_security_context_manager_v1", FOR_FREE},
	{"ext_session_lock_manager_v1", FOR_FREE},
	{"wp_drm_lease_device_v1", FOR_FREE},
	{"zwlr_layer_shell_v1", FOR_FREE},
	{"zwlr_data_control_manager_v1", FOR_FREE},
	{"ext_data_control_manager_v1", FOR_FREE},
	{"zwlr_foreign_toplevel_manager_v1", FOR_FREE},
	{"ext_foreign_toplevel_list_v1", FOR_FREE},
	{"ext_workspace_manager_v1", FOR_FREE},
	{"zwlr_output_manager_v1", FOR_FREE},
	{"zwlr_output_power_manager_v1", FOR_FREE},
};

static bool has(const struct wl_list *list, const struct wl_client *client) {
	const struct friend *friend;
	if (list->next == NULL) {
		return false;
	}
	wl_list_for_each(friend, list, link) {
		if (friend->client == client) {
			return true;
		}
	}
	return false;
}

bool trust_has(const struct wl_client *client) {
	return has(&parts.friends, client);
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct friend *friend = wl_container_of(listener, friend, destroy);
	wl_list_remove(&friend->link);
	wl_list_remove(&friend->destroy.link);
	free(friend);
}

static bool keep(struct wl_list *list, struct wl_client *client) {
	struct friend *friend = calloc(1, sizeof(*friend));
	if (friend == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot trust a program");
		return false;
	}
	friend->client = client;
	friend->destroy.notify = on_destroy;
	wl_client_add_destroy_listener(client, &friend->destroy);
	wl_list_insert(list, &friend->link);
	return true;
}

// The session of the program that has just come, or -1 when that is gone already: then its number may be that of
// another one.
static pid_t session_of(struct wl_client *client) {
	pid_t number;
	int program = -1;
	socklen_t size = sizeof(program);
	wl_client_get_credentials(client, &number, NULL, NULL);
	const bool known = getsockopt(wl_client_get_fd(client), SOL_SOCKET, SO_PEERPIDFD, &program, &size) == 0;
	const bool gone = !known && errno != ENOPROTOOPT; // An older Linux cannot say it.
	const pid_t session = getsid(number);
	struct pollfd end = {.fd = program, .events = POLLIN};
	const bool ended = known && poll(&end, 1, 0) != 0;
	if (known) {
		close(program);
	}
	return gone || ended ? -1 : session;
}

static bool is_started_as_trusted(struct wl_client *client) {
	const struct leader *leader;
	const pid_t session = session_of(client);
	wl_list_for_each(leader, &leaders, link) {
		if (leader->number == session) {
			return true;
		}
	}
	return false;
}

// Nobody asks again later. The program may have ended by then and left its connection to another one, and its number
// too.
static void on_created(struct wl_listener *listener, void *data) {
	if (is_started_as_trusted(data)) {
		keep(&parts.started, data);
	}
}

bool trust_hides(const struct wl_client *client, const struct wl_global *global) {
	const char *name = wl_global_get_interface(global)->name;
	for (size_t at = 0; at < sizeof(guards) / sizeof(guards[0]); at++) {
		if (strcmp(guards[at].name, name) != 0) {
			continue;
		}
		if (parts.server->trusts_all || trust_has(client)) {
			return false;
		}
		if (wlr_security_context_manager_v1_lookup_client(parts.sandboxes, client) != NULL) {
			return true;
		}
		switch (guards[at].who) {
		case FOR_FREE:
			return false;
		case FOR_DESKTOP:
			return parts.server->has_desktop;
		case FOR_TRUSTED:
			return !(settings()->trust == TRUST_ALL && !parts.server->has_desktop) && !has(&parts.started, client);
		}
	}
	return false;
}

// Whether something else that belongs to this session is still there.
static bool leads(pid_t number) {
	DIR *all = opendir("/proc");
	const struct dirent *one;
	bool found = all == NULL; // Nobody knows.
	while (!found && (one = readdir(all)) != NULL) {
		const pid_t other = (pid_t)strtol(one->d_name, NULL, 10);
		found = other > 0 && other != number && getsid(other) == number;
	}
	if (all != NULL) {
		closedir(all);
	}
	return found;
}

// Nobody else gets the number of a program that has ended as long as we do not wait for it. So this happens only once all of
// its session is gone.
static void forget_leaders(void) {
	struct leader *leader, *next;
	wl_list_for_each_safe(leader, next, &leaders, link) {
		siginfo_t end = {0};
		if (waitid(P_PID, (id_t)leader->number, &end, WEXITED | WNOHANG | WNOWAIT) == 0 && end.si_pid != 0 &&
				!leads(leader->number)) {
			waitpid(leader->number, NULL, 0);
			wl_list_remove(&leader->link);
			free(leader);
		}
	}
}

void trust_run(const char *line) {
	forget_leaders();
	struct leader *leader = calloc(1, sizeof(*leader));
	if (leader == NULL || (leader->number = run_child(line)) < 0) {
		free(leader);
		return;
	}
	wl_list_insert(&leaders, &leader->link);
}

static void let_in(struct server *server, int file) {
	struct wl_client *client = wl_client_create(server->display, file);
	if (client == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot let a program of the desktop in");
		close(file);
	} else if (!keep(&parts.friends, client)) {
		wl_client_destroy(client);
	}
}

static void stop(void) {
	if (parts.source != NULL) {
		wl_event_source_remove(parts.source);
		parts.source = NULL;
		close(parts.socket);
	}
}

static int on_readable(int socket, uint32_t what, void *data) {
	char byte;
	union {
		struct cmsghdr header;
		char bytes[CMSG_SPACE(sizeof(int))];
	} control;
	struct iovec text = {.iov_base = &byte, .iov_len = 1};
	struct msghdr message = {
		.msg_iov = &text,
		.msg_iovlen = 1,
		.msg_control = control.bytes,
		.msg_controllen = sizeof(control.bytes),
	};
	ssize_t got = recvmsg(socket, &message, MSG_CMSG_CLOEXEC | MSG_DONTWAIT);
	if (got < 0 && (errno == EAGAIN || errno == EINTR)) {
		return 0;
	}
	if (got <= 0) {
		stop(); // The session has gone.
		return 0;
	}
	for (struct cmsghdr *part = CMSG_FIRSTHDR(&message); part != NULL; part = CMSG_NXTHDR(&message, part)) {
		if (part->cmsg_level == SOL_SOCKET && part->cmsg_type == SCM_RIGHTS && part->cmsg_len == CMSG_LEN(sizeof(int))) {
			int file;
			memcpy(&file, CMSG_DATA(part), sizeof(file));
			let_in(data, file);
		}
	}
	return 0;
}

bool trust_sandbox(const struct wl_client *client, const char **program, const char **engine) {
	const struct wlr_security_context_v1_state *state =
		wlr_security_context_manager_v1_lookup_client(parts.sandboxes, client);
	*program = state != NULL ? state->app_id : NULL;
	*engine = state != NULL ? state->sandbox_engine : NULL;
	return state != NULL;
}

bool trust_start(struct server *server, int socket) {
	wl_list_init(&parts.friends);
	wl_list_init(&parts.started);
	parts.created.notify = on_created;
	wl_display_add_client_created_listener(server->display, &parts.created);
	parts.server = server;
	parts.sandboxes = wlr_security_context_manager_v1_create(server->display);
	if (parts.sandboxes == NULL) {
		return false;
	}
	if (socket < 0) {
		return true;
	}
	// No program that is started from here may hold it.
	if (fcntl(socket, F_SETFD, FD_CLOEXEC) < 0) {
		wlr_log_errno(WLR_ERROR, "Nobody can come through the socket for the desktop");
		return false;
	}
	parts.socket = socket;
	parts.source = wl_event_loop_add_fd(server->loop, socket, WL_EVENT_READABLE, on_readable, server);
	return parts.source != NULL;
}

void trust_finish(struct server *server) {
	struct leader *leader, *next;
	stop();
	wl_list_remove(&parts.created.link);
	// They go on by themselves until they notice that the screens are gone.
	wl_list_for_each_safe(leader, next, &leaders, link) {
		wl_list_remove(&leader->link);
		free(leader);
	}
}
