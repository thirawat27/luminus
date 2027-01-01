// It runs in a window of another desktop, under the names that somebody has chosen: nested <luminus>
#define _GNU_SOURCE
#include <signal.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"

static const char *manager;
static char said[1 << 14];

static int ask(const char *words) {
	char line[512];
	snprintf(line, sizeof(line), "%s %s 2>&1", manager, words);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	const int state = pclose(pipe);
	CHECK(WIFEXITED(state));
	return WEXITSTATUS(state);
}

static pid_t begin(const char *const more[4]) {
	const pid_t inner = fork();
	CHECK(inner >= 0);
	if (inner == 0) {
		prctl(PR_SET_PDEATHSIG, SIGKILL);
		setenv("WLR_BACKENDS", "wayland", 1);
		execl(manager, manager, "--config", "none", more[0], more[1], more[2], more[3], (char *)NULL);
		_exit(127);
	}
	return inner;
}

static int end(pid_t inner) {
	int state;
	CHECK(waitpid(inner, &state, 0) == inner && WIFEXITED(state));
	return WEXITSTATUS(state);
}

static bool shows(struct program *program, const char *title) {
	char what[64];
	snprintf(what, sizeof(what), "\"title\":\"%s\"", title);
	for (int times = 0; times < 250; times++) {
		program_settle(program);
		CHECK(ask("get windows") == 0);
		if (strstr(said, what) != NULL && strstr(said, "\"program\":\"luminus\"") != NULL) {
			return true;
		}
		usleep(20000);
	}
	fprintf(stderr, "no %s in %s\n", what, said);
	return false;
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	struct program *program = program_start(manager);
	char path[128];
	snprintf(path, sizeof(path), "%s/work", program->folder);

	const pid_t inner = begin((const char *const[4]){"--socket", "work", "--title", "At work"});
	CHECK(shows(program, "At work") && access(path, F_OK) == 0);
	// Nobody else can have this name now.
	CHECK(end(begin((const char *const[4]){"--socket", "work"})) != 0);
	CHECK(kill(inner, SIGTERM) == 0 && end(inner) == 0 && access(path, F_OK) != 0);

	const pid_t other = begin((const char *const[4]){NULL});
	CHECK(shows(program, "Luminus - WL-1"));
	CHECK(kill(other, SIGTERM) == 0 && end(other) == 0);

	CHECK(ask("--socket") == 2 && ask("--socket ../work") == 2 && ask("--socket ''") == 2);
	CHECK(ask("--version") == 0 && strncmp(said, "luminus", 7) == 0 && strstr(said, ", with wlroots 0.20.") != NULL);
	program_end(program);
	return EXIT_SUCCESS;
}
