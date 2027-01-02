# Tests

```sh
meson test -C build                       # all of them
meson test -C build 'tabs plain'          # one, without a graphics card
meson test -C build tabs --print-errorlogs
```

Each test starts a real Luminus without a screen, opens windows in it, moves a pointer that does not exist, and looks at
the picture that comes out.

- `tabs plain` tests `luminus-plain`. It works everywhere.
- `tabs` tests `luminus`, and is only there on a computer with a graphics card in `/dev/dri/renderD128`. The card of the
  module `vgem` is enough.
- `documents` compares these pages with the program.
- Nothing moves by itself in them, since they set `LUMINUS_STILL=1`. Only `ease`, `glide`, `goals`, `motions` and
  `swipes` look at the animations.

## With the memory checkers

Before you send something, run all of them with the checkers for wrong memory as well. This builds Luminus twice in a
folder of its own, and leaves nothing behind:

```sh
sh tests/run.sh
```

It needs the libraries in the place where `package/libraries.sh` puts them.

## With programs that do anything

`random` starts programs that make things of every protocol, send requests with odd values in any order, and go in the
middle of it. Each one follows from a number, its seed, which the test prints. The usual run takes always the same 40.
Take others after you have changed how Luminus answers programs, best with the memory checkers:

```sh
meson test -C build 'random plain'
WLR_RENDERER=pixman build/test-random build/luminus-plain 1188     # one seed, such as one that has failed
WLR_RENDERER=pixman build/test-random build/luminus-plain 5000 600 # 600 of them, from 5000 on
```

What goes wrong there may also come from those before it. Once you know why, write a small test for it, such as those in
[odd.c](../tests/odd.c) and [oddhand.c](../tests/oddhand.c).

## With real programs

These need a package and [Docker](building.md), and run in a container of Debian or Arch, so nothing changes on your
computer:

```sh
sh package/run.sh debian package made
sh package/run.sh debian programs made            # each trial of tests/real/programs.py
sh package/run.sh debian programs made lock sharing # only these
sh package/run.sh debian load made 3600           # an hour of much work
```

- `programs` types into a terminal, a browser, GTK, Qt and X11 programs, locks the screen with `swaylock`, writes
  Chinese with `fcitx5`, shares a screen with Firefox, and more. What cannot be tried on this computer is called `LEFT
  OUT`.
- `load` opens and closes many windows, uses every action in any order, changes the settings and the screens all the
  time, and watches the memory, the open files and how fast Luminus answers.

With `LUMINUS_KEPT=<folder>` the logs and a picture of what went wrong stay there.

## In a virtual machine

This starts [the image for a USB stick](hardware.md) in QEMU, logs in at its login screen, and does what a person does
with a mouse, a finger and a keyboard of the kernel. It looks at the pictures on the screen:

```sh
sh package/run.sh debian package made
sh package/run.sh debian image made
sh package/run.sh debian machine made
```

With `/dev/kvm` it takes a few minutes, and without it perhaps half an hour. The pictures, the journal and a report are
in `made/machine` afterwards. [machine.sh](../package/machine.sh) has more words, such as `--bios`.

## Write one

This is a whole test. It opens a window and fills the screen with it:

```c
// Filling the screen: fill <luminus>
#include <linux/input-event-codes.h>

#include "program.h"

enum {
	RED = 0xffff0000,
	SUPER = 64,
};

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]);
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	CHECK(red->active && !red->maximized);

	keys_press(program, SUPER, KEY_UP, 0);
	CHECK(red->maximized && red->width == 1280 && red->height == 720);
	const struct shot shot = shot_screen(program);
	CHECK(shot_dot(&shot, 5, 5) == RED);

	program_end(program);
	return EXIT_SUCCESS;
}
```

1. Save it as `tests/fill.c`.
2. Add `'fill'` to the list of tests in `meson.build`.
3. Run `meson test -C build 'fill plain'`.

[program.h](../tests/program.h) has everything that a test can do: windows, layers, keys, the pointer, and pictures of
the screen. Settings go into a file, which `program_start_with` takes.

## What makes a good test

- It fails without your change. Try that.
- It looks at what a person would see: the picture, the size, and which window has the keyboard.
- It waits for something and not for a time, wherever that is possible. `program_settle` waits until Luminus has done
  all that it was asked for.
- `CHECK` says which line was not so.
