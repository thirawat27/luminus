// Workspaces with names, that end somewhere, and that go together on all screens: named <luminus>
#define _GNU_SOURCE
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "xdg-shell-client.h"

enum { RED = 0xffff0000 };

static const char *manager;
static char path[] = "/tmp/luminus-named-XXXXXX";
static char said[1 << 14];

static int ask(struct program *program, const char *words) {
	char line[256];
	snprintf(line, sizeof(line), "%s %s 2>&1", manager, words);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	const int state = pclose(pipe);
	CHECK(WIFEXITED(state));
	if (program != NULL) {
		program_settle(program);
	}
	return WEXITSTATUS(state);
}

static bool says(const char *part) {
	if (strstr(said, part) == NULL) {
		fprintf(stderr, "%s\nhas no %s\n", said, part);
		return false;
	}
	return true;
}

static void act(struct program *program, const char *what) {
	char words[128];
	snprintf(words, sizeof(words), "do '%s'", what);
	CHECK(ask(program, words) == 0 && said[0] == '\0');
}

// The number of what each screen shows, such as "13", with the newest screen first.
static bool shows(struct program *program, const char *expected) {
	char seen[16] = "";
	size_t length = 0;
	CHECK(ask(program, "get screens") == 0);
	for (const char *at = said; (at = strstr(at, "{\"number\":")) != NULL; at++) {
		const char *shown = strstr(at, "\"shown\":");
		CHECK(shown != NULL && length < sizeof(seen) - 3);
		if (strncmp(shown + 8, "true", 4) == 0) {
			seen[length++] = at[10];
		}
	}
	seen[length] = '\0';
	if (strcmp(seen, expected) != 0) {
		fprintf(stderr, "%s is shown, and not %s\n", seen, expected);
		return false;
	}
	return true;
}

static void save(struct program *program, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	if (program != NULL) {
		usleep(120000);
		program_settle(program);
	}
}

static void wrong(void) {
	char words[64];
	snprintf(words, sizeof(words), "check %s", path);
	save(NULL, "key super+m = workspace to Mail, maximize\nworkspace 2 = Mail\nkey super+n = workspace take to maill\n"
		"workspace 0 = None\nworkspace 3 = a, b\nworkspace = x\nkey super+o = workspace to\nworkspaec 2 = Mail\n");
	CHECK(ask(NULL, words) == 1);
	CHECK(strstr(said, "Line 1:") == NULL && strstr(said, "Line 2:") == NULL);
	CHECK(says("Line 3: No workspace is called \"maill\". Perhaps it is \"Mail\"\n") && says("Line 4: A workspace has a num"));
	CHECK(says("Line 5: The name of a workspace") && says("Line 6: ") && says("Line 7: \"workspace to\" does not say"));
	CHECK(says("Line 8: There is no setting \"workspaec 2\". Perhaps it is \"workspace"));
	save(NULL, "key super+m = workspace to Mail\n");
	CHECK(ask(NULL, words) == 1 && says("Line 1: No workspace is called \"Mail\". A line such as"));
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	const int file = mkstemp(path);
	CHECK(file >= 0 && close(file) == 0);
	wrong();

	save(NULL, "titles = no\nworkspaces = 3\nworkspace 2 = Mail\nworkspace 5 = Late \"one\"\n");
	struct program *program = program_start_with(manager, path);
	CHECK(shows(program, "1") && says("{\"number\":2,\"name\":\"Mail\",\"shown\":false") && says("{\"number\":1,\"shown\":true"));
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	act(program, "workspace send to mail");
	CHECK(shows(program, "1"));
	act(program, "workspace to MAIL");
	CHECK(shows(program, "2") && red->active);
	act(program, "workspace take to Late \"one\""); // It is made for that.
	CHECK(shows(program, "5") && red->active && says("{\"number\":5,\"name\":\"Late \\\"one\\\"\",\"shown\":true,\"windows\":1"));
	CHECK(ask(program, "do workspace to Nowhere") == 1 && says("No workspace is called \"Nowhere\""));

	// After the last one comes the first one, unless somebody does not want that.
	act(program, "workspace next");
	CHECK(shows(program, "1"));
	save(program, "titles = no\nworkspace 1 = Mail\nworkspaces around = no\n");
	CHECK(shows(program, "1") && says("{\"number\":1,\"name\":\"Mail\"") && says("{\"number\":2,\"shown\":false"));
	act(program, "workspace previous");
	act(program, "workspace previous used");
	CHECK(shows(program, "1"));
	act(program, "workspace 5");
	act(program, "workspace next");
	CHECK(shows(program, "5"));

	// Each screen has its own, or all go together.
	CHECK(kill(program->manager, SIGUSR1) == 0);
	program_settle(program);
	CHECK(shows(program, "15"));
	save(program, "titles = no\nworkspaces together = yes\n");
	CHECK(shows(program, "55"));
	act(program, "workspace 2");
	CHECK(shows(program, "22"));
	act(program, "screen next");
	act(program, "workspace 3");
	CHECK(shows(program, "33") && says("\"active\":true"));
	act(program, "workspace add");
	CHECK(shows(program, "66"));
	act(program, "workspace remove");
	CHECK(shows(program, "55") && strstr(said, "{\"number\":6") == NULL);
	act(program, "workspace 1");
	act(program, "workspace remove");
	CHECK(shows(program, "11") && strstr(said, "{\"number\":5") == NULL);
	// A new screen shows what the others do, and the window that is used stays so.
	CHECK(kill(program->manager, SIGUSR2) == 0);
	program_settle(program);
	act(program, "workspace 3");
	struct sheet *blue = window_open(program, 300, 200, 0xff0000ff, "blue");
	CHECK(kill(program->manager, SIGUSR1) == 0);
	program_settle(program);
	CHECK(shows(program, "33") && blue->active);
	save(program, "titles = no\n");
	act(program, "workspace 2");
	CHECK(shows(program, "32"));
	program_end(program);
	CHECK(unlink(path) == 0);
	return EXIT_SUCCESS;
}
