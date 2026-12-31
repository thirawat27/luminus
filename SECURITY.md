# Security

Please do not write about a problem with security in a public issue. Open the tab **Security** of this repository and
choose **Report a vulnerability**. Only the people who look after Luminus see it there.

Say what somebody could do with it, how to see it, and which version you have. Leave out what is private, such as
passwords or whole logs.

Until the first release only the newest code is looked after.

## What Luminus promises

- A program does not see the keys that another one gets, unless you have made it your input method.
- No program can look at the screen, or type and click for you, unless your settings name it with `start trusted` or
  `run trusted`, or say `trust = all`. The keys for pictures of the screen name such programs from the beginning, and
  so does sharing a screen, which asks you each time which one. That question has
  [a limit](#what-it-does-not-promise). See [who may see the screen](docs/share.md#who-may-see-the-screen).
- A program in a sandbox that tells of itself with `security-context`, as Flatpak does, gets none of this, whatever the
  settings say. It also cannot lock the screens, lie above the windows, read the clipboard in the background, or see and
  move the windows of others.
- `luminus do` cannot start a trusted program or keep a picture of the screen, unless the settings say `trust = all`.
- While the screens are locked no input method gets a key.
- While the screens are locked nothing else is seen, clicked or typed into, also if the program that locked them
  crashes. Those with whom you share a window see its last picture until you unlock them.
- Only programs that a desktop has started through its own socket see `luminus-shell`.
- No program can end Luminus with what it sends, such as impossible sizes or thousands of menus in each other.
- Only programs of the same person can use `luminus do`, `get` and `watch`. The socket is closed for all others.

If one of these is not so, it is a problem with security.

## What it does not promise

- Programs for X11 can hear and see each other. That is how X11 works.
- The question of what to share only holds programs in a sandbox. Any other one can ask `xdg-desktop-portal-wlr` itself,
  which gives it a picture of the screen without a question. With `sharing = no` it cannot.
- A program that can write to your files can also write to the settings of Luminus, and name itself there. Only a
  sandbox stops such a program.
- Every program that is not in a sandbox can read the clipboard, move windows with the protocols for bars, and change
  the screens.
- Every program of yours can use `luminus do run`, so it can start others. It could do that without Luminus as well.
  Programs in a sandbox reach the socket only if the sandbox lets them.
- A program can still use much memory and time of the computer, for example with thousands of windows.
- `--trust-all` takes all of this protection away. It is only for tests.
