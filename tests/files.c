// Settings in several files: files <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "xdg-shell-client.h"

enum { RED = 0xffff0000 };

static const char *manager;
static char folder[] = "/tmp/luminus-files-XXXXXX";
static char said[1 << 15];

static void save(const char *name, const char *text) {
	char path[128];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static void make(const char *name) {
	char path[128];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	CHECK(mkdir(path, 0700) == 0);
}

static int check(const char *path) {
	char line[256];
	snprintf(line, sizeof(line), "%s check %s", manager, path);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	const int state = pclose(pipe);
	CHECK(WIFEXITED(state));
	fputs(said, stderr);
	return WEXITSTATUS(state);
}

static bool says(const char *part) {
	char whole[512];
	snprintf(whole, sizeof(whole), part, folder); // Some of them name a file.
	return strstr(said, whole) != NULL;
}

static bool lies(struct program *program, struct sheet *red, int left, int top) {
	int box[4] = {0, 0, -1, -1};
	usleep(120000);
	program_settle(program);
	const struct shot shot = shot_screen(program);
	const bool found = shot_find(&shot, red->color, box) && box[0] == left && box[1] == top;
	if (!found) {
		fprintf(stderr, "it is at %d,%d\n", box[0], box[1]);
	}
	return found;
}

int main(int count, char *words[]) {
	char path[128];
	CHECK(count == 2 && mkdtemp(folder) != NULL);
	manager = words[1];
	make("own");
	make("own/luminus");
	make("all");
	make("all/luminus");
	make("kept");
	snprintf(path, sizeof(path), "%s/own", folder);
	CHECK(setenv("XDG_CONFIG_HOME", path, 1) == 0);
	snprintf(path, sizeof(path), "/nowhere:%s/all", folder);
	CHECK(setenv("XDG_CONFIG_DIRS", path, 1) == 0);
	CHECK(setenv("HOME", folder, 1) == 0);

	// What is wrong is told with the file that has it, and a file inside of itself comes to an end.
	save("own/luminus/luminus.conf", "gap = 8\ngapp = 8\ninclude = keys.conf\ninclude = none.conf\ninclude = ~/kept\n"
		"include =\ninclude = ../../kept/round.conf\n");
	save("own/luminus/keys.conf", "\xef\xbb\xbf# more\nkey super+q = maximise\n");
	save("kept/round.conf", "include = round.conf\n");
	save("all/luminus/luminus.conf", "corners = many\n");
	CHECK(check("") == 1);
	CHECK(says("%s/all/luminus/luminus.conf, line 1: ") && says("\nLine 2: There is no setting \"gapp\"") &&
		says("%s/own/luminus/keys.conf, line 2: Nothing is called \"maximise\"") &&
		says("\nLine 4: \"none.conf\" cannot be read: ") && says("\nLine 5: \"~/kept\" is not a file") &&
		says("\nLine 6: \"include\" does not say which file") &&
		says("round.conf, line 1: This file is inside of itself"));
	// Whoever names a file means only that one.
	snprintf(path, sizeof(path), "%s/own/luminus/keys.conf", folder);
	CHECK(check(path) == 1 && says("\nLine 2: ") && !says("%s/all"));

	// The own file is a link, and the other one lies where it leads to. The later line counts.
	snprintf(path, sizeof(path), "rm %s/own/luminus/*; ln -s ../../kept/main.conf %s/own/luminus/luminus.conf", folder, folder);
	CHECK(system(path) == 0);
	save("all/luminus/luminus.conf", "titles = no\ngap = 30\n");
	save("kept/main.conf", "include = part.conf\n");
	save("kept/part.conf", "# nothing yet\n");
	struct program *program = program_start_with(manager, "");
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	snprintf(path, sizeof(path), "%s do snap left", manager);
	CHECK(system(path) == 0 && lies(program, red, 30, 30));
	save("kept/part.conf", "gap = 10\n");
	CHECK(lies(program, red, 10, 10));
	save("kept/main.conf", "include = part.conf\ngap = 20\n");
	CHECK(lies(program, red, 20, 20));
	save("kept/main.conf", "include = later.conf\n");
	CHECK(lies(program, red, 30, 30));
	save("kept/later.conf", "gap = 40\n");
	CHECK(lies(program, red, 40, 40));
	save("kept/main.conf", "\n");
	save("all/luminus/luminus.conf", "titles = no\ngap = 50\n");
	CHECK(lies(program, red, 50, 50));
	program_end(program);

	// Whoever has no settings gets some. Variables with passwords may stand there one day, so nobody else can read them.
	struct stat about;
	snprintf(path, sizeof(path), "%s/new", folder);
	CHECK(setenv("XDG_CONFIG_HOME", path, 1) == 0);
	program_end(program_start_with(manager, ""));
	CHECK(stat(path, &about) == 0 && (about.st_mode & 0777) == 0700);
	snprintf(path, sizeof(path), "%s/new/luminus/luminus.conf", folder);
	CHECK(stat(path, &about) == 0 && (about.st_mode & 0777) == 0600);

	snprintf(path, sizeof(path), "rm -r %s", folder);
	CHECK(system(path) == 0);
	return EXIT_SUCCESS;
}
