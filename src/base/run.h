// Starts programs, which then go on by themselves.
#ifndef LUMINUS_RUN_H
#define LUMINUS_RUN_H

#include <stdbool.h>
#include <sys/types.h>

// This is a line for the shell.
void run(const char *line);
// The same, but the program stays a child of ours, which has to be waited for. It leads a session with its own number, to
// which everything belongs that it starts. Less than 0 when it cannot be started.
pid_t run_child(const char *line);
// Whether that one has ended. Then its number belongs to nobody any more.
bool run_ended(pid_t program);
// Waits until it is done, but not for longer than so many milliseconds. Then it goes on by itself.
void run_wait(const char *line, int most);

#endif
