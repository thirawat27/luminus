# Try it on your computer

```sh
luminus-report | less      # on the stick: what a report needs
```

One real computer has been tried so far, and it works there. With this image you can try yours, without installing
anything: the computer starts from a USB stick, and what is on its disks stays as it is. Fifteen minutes are enough.

## What you need

- A USB stick with 2 GB or more. **Everything on it is deleted.**
- A computer with a processor from Intel or AMD (x86_64), and 4 GB of memory or more
- The image, `try-luminus-….iso`

Whoever is logged in at GitHub can load it for 14 days after it was made: choose the newest green run of
[the workflow "Image"](https://github.com/thirawat27/luminus/actions/workflows/image.yml), and take `try-luminus` at the
end of its page. That is a ZIP file with the image in it. Everybody with Docker and a [copy of the source code](building.md)
can make it, with 5 GB of room on the disk:

```sh
sh package/run.sh debian package made
sh package/run.sh debian image made         # made/try-luminus-….iso
sh package/run.sh debian machine made       # if you want: tries it in a virtual machine
```

Beside the image is a file with its sum. This says whether it is whole:

```sh
cd made && sha256sum -c try-luminus-*.iso.sha256
```

## Write it to the stick

> [!CAUTION]
> This deletes the whole stick, and a wrong name deletes another disk. Take out all other sticks and disks first. Look
> at the list without your stick, plug it in, and look again: it is the one that is new. Its size has to fit, too.

### Linux

```sh
lsblk -o NAME,SIZE,MODEL,TRAN        # without the stick, and then once more with it
```

The stick is new in the list, and has `usb` at the end. Take its whole name, such as `sdx`, and not `sdx1`. If a
window with its files has opened, close it, and unmount the stick. Then, with the right name instead of `sdx`:

```sh
sudo dd if=try-luminus-….iso of=/dev/sdx bs=4M conv=fsync status=progress
```

### Windows

1. Start [Rufus](https://rufus.ie). Under "Device" is only what is a USB stick. Look at its size and letter.
2. Choose the image with "Select", and press "Start".
3. If it asks how to write it, take **"DD image"**. The other way does not work.

### macOS

```sh
diskutil list external               # without the stick, and then once more with it
diskutil unmountDisk /dev/disk9      # with the right number instead of 9
sudo dd if=try-luminus-….iso of=/dev/rdisk9 bs=4m
```

If macOS says afterwards that it cannot read the disk, choose "Eject". A Mac with a chip from Apple cannot start from
it.

The image has started from a stick on one real computer, and in a virtual machine. Nobody has told yet about each of
these three ways.

## Start from it

1. Shut the computer down. In Windows hold Shift while you click "Shut down", so that it really ends.
2. Plug the stick in, switch the computer on, and press the key for its boot menu at once. Often it is F12, F11, F10, F9
   or Esc. On a Mac hold Option.
3. Choose the USB stick. Secure Boot can stay on.
4. In the menu take "Try Luminus". If the screen stays black later, start again and take "without the driver of the
   graphics card".
5. At the login screen the name is **live**, and the password is **live** as well. With F3 you choose the session:
   "Luminus", or "Luminus without effects".

The stick has to stay plugged in. Everything that you do is in memory only, and is gone when the computer is off.

What it does not touch, and what it can do:

- It opens no disk of the computer, and uses no swap there. The test in the virtual machine compares a disk before and
  after. You can still open one yourself, with `sudo`.
- It does not set the clock of the computer. So the time may be some hours wrong.
- There is no SSH and no other open port. Somebody who sits in front of it can do everything with the password above.
- It is Debian 13 with Luminus. For graphics cards, wifi and sound it also has firmware from `non-free-firmware`: only
  its makers have the source code of that.

`nmtui` in a terminal connects to a wifi.

## What to look at

Super+Enter opens a terminal, Super alone the list of programs, and Super+X the menu to end it. Write down "yes", "no"
or what you saw.

| | Try this | It is right when | What happened |
|---|---|---|---|
| 1 | Log in with "Luminus" | A dark screen with a bar at the top, within some seconds | |
| 2 | `luminus-report \| grep 'It runs as'` | `luminus`, and not `luminus-plain`, on a computer with a graphics card | |
| 3 | Look at two windows, one over the other | A soft shadow, round corners, and letters that are sharp | |
| 4 | `luminus get screens`, and `wlr-randr` | Each screen is there, with its best size and rate | |
| 5 | `wlr-randr --output NAME --scale 1.5`, and then `--scale 1` | Everything is larger, and nothing is missing | |
| 6 | The same with `--mode 1920x1080@60` | The screen changes, and comes back with the old numbers | |
| 7 | Mouse: move a title, pull an edge, scroll in Firefox | The pointer is never late, and never lost | |
| 8 | Touchpad: tap, tap with two fingers, scroll with two | A click, a right click, and scrolling as usual | |
| 9 | Touchpad: three fingers to the left and to the right | The next workspace comes along with the fingers | |
| 10 | Touchscreen: tap, move a title, hold a finger still | As with a mouse, and holding is the right button | |
| 11 | Plug in a second screen, move a window there, unplug it | The window comes back to the first screen | |
| 12 | `systemctl suspend`, and wake it | The picture comes back, and all windows are there | |
| 13 | Close the lid, wait, and open it | The same | |
| 14 | Super+L, a wrong password, and then `live` | Only the right one opens it | |
| 15 | Ctrl+Alt+F2, and Ctrl+Alt+F7 back | A console with a login, and then Luminus again | |
| 16 | Print, and then `ls ~/Pictures` | A picture of the screen | |
| 17 | Super+B for Firefox, a page for video calls, share the screen | It asks which screen, and the others see it | |
| 18 | `fcitx5 -d`, and write something in Firefox | Letters come once. Ctrl+Space changes to Chinese | |
| 19 | The keys for sound and brightness | They do what they say | |
| 20 | `neverball` | It is smooth, and the mouse tilts the floor | |
| 21 | `glmark2-es2-wayland --fullscreen` | It is smooth, and not torn | |
| 22 | `wlsunset -T 4001 -t 4000 -S 23:58 -s 23:59` for some seconds | Warmer colors, until you press Ctrl+C | |
| 23 | Super+X, "End Luminus" | The login screen comes back | |

If Luminus is stuck, Ctrl+Alt+F2 leads to a console. Log in there, and write `luminus-report > report.txt` before you
end anything with `pkill luminus`.

## Tell how it went

Also when all is well. This makes the text for a report, and puts it where you can paste it, for example into an issue
in Firefox:

```sh
luminus-report | wl-copy
```

It says which system, computer, graphics card, screens and mice there are, which settings are not the usual ones, and
what Luminus has written to its log. It leaves out the name of the person and the computer, and the numbers of
screens. Of your settings it leaves out the values of `environment` and the titles of windows. There may still be
something in it that nobody should know, such as a password in a command that a key starts, or the name of a mouse. So
read it before you send it.

Then [open an issue](https://github.com/thirawat27/luminus/issues) with this text and the table. Where Luminus is
installed and not started from the stick, the same command is `sh package/report.sh` in its source code.
