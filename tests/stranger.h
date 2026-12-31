// A program that sends anything in any order. It makes things of every protocol, sends requests with odd values, and
// takes the things away again.
#ifndef LUMINUS_TEST_STRANGER_H
#define LUMINUS_TEST_STRANGER_H

#include <stdbool.h>
#include <stdint.h>

extern unsigned long stranger_sent, stranger_thrown_out; // requests, and how often it was, by all of them

// Everything it does follows from this number. With an even one it is a trusted program.
void stranger_comes(uint32_t seed);
// Does some more. False when it was thrown out.
bool stranger_does(void);
void stranger_goes(void); // in the middle of it
uint32_t chance(uint32_t below);

#endif
