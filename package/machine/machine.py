"""A virtual machine with a screen, a mouse, a keyboard and fingers, and what can be asked about it. For session.py."""
import base64
import json
import os
import re
import socket
import struct
import subprocess
import time
import zlib

FIRMWARE = "/usr/share/OVMF/OVMF_%s_4M.ms.fd"
FAST = os.path.exists("/dev/kvm")
SLOWER = 1 if FAST else 5
# What a key of an American keyboard is called in QEMU.
SIGNS = {" ": "spc", "-": "minus", "=": "equal", "[": "bracket_left", "]": "bracket_right", ";": "semicolon",
         "'": "apostrophe", "\\": "backslash", ",": "comma", ".": "dot", "/": "slash", "\n": "ret"}
SHIFTED = dict(zip('_+{}:"|<>?!@#$%^&*()~', "-=[];'\\,./1234567890`"))

# The image has nothing in it for a test. The firmware of a virtual machine may give systemd another service, and this
# one is a shell for questions about how things are. Nobody can reach it on a real computer.
SERVICE = """[Unit]
DefaultDependencies=no
StartLimitIntervalSec=0
After=dbus.socket
[Service]
ExecStart=/bin/sh -c 'exec /bin/sh <> /dev/virtio-ports/luminus >&0 2>&1'
Restart=always
RestartSec=1
"""


class Failure(Exception):
    pass


def until(what, test, seconds=20):
    """Waits until the test gives something, and gives it back."""
    end = time.monotonic() + seconds * SLOWER
    while True:
        found = test()
        if found:
            return found
        if time.monotonic() > end:
            raise Failure("%s, but not within %d seconds" % (what, seconds * SLOWER))
        time.sleep(0.2)


class Picture:
    """What is seen on a screen."""

    def __init__(self, path):
        with open(path, "rb") as file:
            kind, size, _, self.dots = file.read().split(b"\n", 3)
        if kind != b"P6":
            raise Failure("this is no picture: " + path)
        self.width, self.height = map(int, size.split())

    def dot(self, x, y):
        at = (int(y) * self.width + int(x)) * 3
        return tuple(self.dots[at:at + 3])

    def box(self, color, step=2):
        """Where this color is, as x, y, width and height, or None."""
        color, row = bytes(color), self.width * 3
        left, top, right, bottom = self.width, self.height, -1, -1
        for y in range(0, self.height, step):
            line = self.dots[y * row:(y + 1) * row]
            if color not in line:
                continue
            found = [x for x in range(0, self.width, step) if line[x * 3:x * 3 + 3] == color]
            if found:
                left, right = min(left, found[0]), max(right, found[-1])
                top, bottom = min(top, y), y
        return (left, top, right - left + step, bottom - top + step) if right >= 0 else None

    def colors(self):
        """How many there are. A screen that shows nothing has one."""
        return len({self.dots[at:at + 3] for at in range(0, len(self.dots) - 3, 3 * 7)})

    def save(self, path):
        def part(name, data):
            return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
        row = self.width * 3
        lines = b"".join(b"\0" + self.dots[y * row:(y + 1) * row] for y in range(self.height))
        with open(path, "wb") as file:
            file.write(b"\x89PNG\r\n\x1a\n"
                       + part(b"IHDR", struct.pack(">IIBBBBB", self.width, self.height, 8, 2, 0, 0, 0))
                       + part(b"IDAT", zlib.compress(lines, 6)) + part(b"IEND", b""))


def disk(path):
    """A disk that is in the computer already: a home that was not closed well, and a place for swap. It has what makes
    a system use, repair or change it without being asked."""
    part = path + ".part"
    with open(path, "wb") as file:
        file.truncate(200 << 20)
    subprocess.run(["sfdisk", "--quiet", path], text=True, check=True, stdout=subprocess.DEVNULL,
                   input="label: gpt\nstart=2048, size=204800, type=H\nstart=206848, size=102400, type=S\n")
    for start, size, make in ((1, 100, ["mkfs.ext4", "-q", "-L", "home"]), (101, 50, ["mkswap"])):
        with open(part, "wb") as file:
            file.truncate(size << 20)
        subprocess.run(make + [part], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if start == 1:
            subprocess.run(["debugfs", "-w", "-R", "feature needs_recovery", part], check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        with open(part, "rb") as file, open(path, "r+b") as whole:
            whole.seek(start << 20)
            whole.write(file.read())
    os.remove(part)


class Machine:
    def __init__(self, image, work, bios=False, card="virtio-vga", display="none"):
        self.work, self.pointer, self.said = work, (0, 0), b""
        disk(work + "/disk")
        drop = "[Unit]\nWants=luminus-questions.service\n"
        words = ["qemu-system-x86_64", "-name", "luminus", "-nodefaults", "-smp", "2" if not FAST else "4", "-m", "3G",
                 "-machine", "q35,smm=on", "-accel", "kvm" if FAST else "tcg,thread=multi",
                 "-cpu", "host" if FAST else "max"]
        if not bios:
            # The firmware of a computer from the shop, which starts only what was signed.
            self.start_file = work + "/firmware"
            with open(FIRMWARE % "VARS", "rb") as old, open(self.start_file, "wb") as new:
                new.write(old.read())
            words += ["-global", "driver=cfi.pflash01,property=secure,value=on",
                      "-drive", "if=pflash,unit=0,format=raw,readonly=on,file=" + FIRMWARE % "CODE",
                      "-drive", "if=pflash,unit=1,format=raw,file=" + self.start_file]
        words += ["-device", "qemu-xhci", "-drive", "if=none,id=stick,format=raw,readonly=on,file=" + image,
                  "-device", "usb-storage,drive=stick,removable=on,bootindex=1",
                  "-drive", "if=none,id=disk,format=raw,file=%s/disk" % work,
                  "-device", "nvme,serial=luminus,drive=disk",
                  "-display", display, "-device", card + ",id=card,max_outputs=2,xres=1280,yres=800",
                  # The second socket of the card. Whoever looks at it says how large the screen there is.
                  "-vnc", "unix:%s/second,display=card,head=1" % work,
                  "-device", "virtio-keyboard-pci", "-device", "virtio-tablet-pci",
                  # As those of the second screen they get only what is meant for them. Otherwise one of them would get
                  # the buttons of the tablet, and nobody knows whether these come before the pointer is there.
                  "-device", "virtio-mouse-pci,display=card,head=1",
                  "-device", "virtio-multitouch-pci,display=card,head=1",
                  "-audiodev", "none,id=sound", "-device", "intel-hda", "-device", "hda-duplex,audiodev=sound",
                  "-netdev", "user,id=net,restrict=on", "-device", "virtio-net-pci,netdev=net",
                  "-device", "virtio-serial-pci", "-chardev", "socket,id=ask,server=on,wait=off,path=%s/ask" % work,
                  "-device", "virtserialport,chardev=ask,name=luminus",
                  "-smbios", self.credential("systemd.extra-unit.luminus-questions.service", SERVICE),
                  "-smbios", self.credential("systemd.unit-dropin.sysinit.target", drop),
                  "-qmp", "unix:%s/qmp,server=on,wait=off" % work]
        with open(work + "/qemu.log", "wb") as log:
            self.process = subprocess.Popen(words, stdout=log, stderr=log, stdin=subprocess.DEVNULL)
        try:
            self.qmp = self.connect("qmp").makefile("rwb")
        except Failure:
            with open(work + "/qemu.log") as log:
                raise Failure("QEMU does not start: " + log.read()) from None
        self.qmp.readline()
        self.order("qmp_capabilities")
        self.shell = self.connect("ask")
        self.shell.settimeout(1)
        self.number = 0

    @staticmethod
    def credential(name, text):
        return "type=11,value=io.systemd.credential.binary:%s=%s" % (name, base64.b64encode(text.encode()).decode())

    def connect(self, name):
        def attempt():
            line = socket.socket(socket.AF_UNIX)
            try:
                line.connect(self.work + "/" + name)
                return line
            except OSError:
                line.close()
                if self.process.poll() is not None:
                    raise Failure("QEMU has ended") from None
                return None
        return until("QEMU has to answer", attempt)

    def order(self, name, **words):
        """Tells QEMU to do something."""
        self.qmp.write(json.dumps({"execute": name, "arguments": words}).encode() + b"\n")
        self.qmp.flush()
        while True:
            line = self.qmp.readline()
            if not line:
                raise Failure("QEMU has ended")
            answer = json.loads(line)
            if "error" in answer:
                raise Failure("QEMU cannot do %s: %s" % (name, answer["error"]["desc"]))
            if "return" in answer:
                return answer["return"]

    def end(self):
        if self.process.poll() is None:
            self.process.terminate()
            self.process.wait()

    # Questions to the system inside.

    def begin_questions(self, meanwhile=lambda: None):
        """The first answer comes once the system is there."""
        def answered():
            meanwhile()
            try:
                self.shell.sendall(b"echo here\n")
                return b"here" in self.shell.recv(4096)
            except socket.timeout:
                return False
        until("the system has to start", answered, 180)

    def ask(self, command, user=None, seconds=30):
        """Does a command of a shell inside as root, or as a person. It gives back if it went well, and what it says."""
        if user:
            quoted = "'" + command.replace("'", "'\\''") + "'"
            command = ("runuser -u %s -- env XDG_RUNTIME_DIR=/run/user/$(id -u %s) sh -c %s" % (user, user, quoted))
        self.number += 1
        mark = "=%d=" % self.number
        self.shell.sendall(("{ %s\n} < /dev/null 2>&1; echo \"%s$?\"\n" % (command, mark)).encode())
        said, end = b"", time.monotonic() + seconds * SLOWER
        while True:
            found = re.search(re.escape(mark).encode() + rb"(\d+)\n", said)
            if found:
                return int(found.group(1)) == 0, said[:found.start()].decode(errors="replace")
            if time.monotonic() > end:
                raise Failure("no answer to: " + command)
            try:
                said += self.shell.recv(65536)
            except socket.timeout:
                pass

    # Eyes.

    def look(self, head=0):
        path = self.work + "/screen"
        self.order("screendump", filename=path, device="card", head=head)
        return Picture(path)

    # Hands.

    def keys(self, *names):
        """Presses all of them, and lets them go."""
        for down in (True, False):
            for name in names if down else reversed(names):
                self.send({"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": name}}})

    def write(self, text):
        for sign in text:
            shift = sign.isupper() or sign in SHIFTED
            sign = SHIFTED.get(sign, sign.lower())
            name = "grave_accent" if sign == "`" else SIGNS.get(sign, sign)
            self.keys(*(["shift", name] if shift else [name]))
            # Nobody says when the system has taken a key, and a keyboard keeps only some of them.
            time.sleep(0.03 * SLOWER)

    def send(self, *events, **where):
        self.order("input-send-event", events=list(events), **where)

    def point(self, x, y, width=1280, height=800):
        """The pointer of the tablet goes there at once."""
        self.pointer = (x, y)
        self.send(*({"type": "abs", "data": {"axis": axis, "value": round(at * 32767 / size)}}
                    for axis, at, size in (("x", x, width), ("y", y, height))))

    def push(self, right, down):
        """The mouse goes a bit."""
        self.send({"type": "rel", "data": {"axis": "x", "value": right}},
                  {"type": "rel", "data": {"axis": "y", "value": down}}, device="card", head=1)

    def button(self, down, name="left"):
        self.send({"type": "btn", "data": {"down": down, "button": name}})

    def click(self, x, y):
        self.point(x, y)
        self.button(True)
        self.button(False)

    def drag(self, x, y, to_x, to_y):
        self.point(x, y)
        self.button(True)
        for step in range(1, 11):
            self.point(x + (to_x - x) * step / 10, y + (to_y - y) * step / 10)
        self.button(False)

    def tap(self, x, y, width=1280, height=800):
        """A finger."""
        def finger(kind, axis="x", value=0):
            return {"type": "mtt", "data": {"type": kind, "slot": 0, "tracking-id": 0, "axis": axis, "value": value}}
        self.send(finger("begin"), finger("data", "x", round(x * 32767 / width)),
                  finger("data", "y", round(y * 32767 / height)), device="card", head=1)
        self.send(finger("end"), device="card", head=1)

    def second_screen(self, width, height):
        """Plugs one in, or takes it away when it has no size. This is a program that looks at screens over the network,
        as far as it has to be one."""
        line = self.connect("second")
        line.settimeout(20 * SLOWER)
        file = line.makefile("rwb")

        def say(data, answer):
            file.write(data)
            file.flush()
            return file.read(answer)
        file.read(12)
        kinds = say(b"RFB 003.008\n", 1)[0]
        file.read(kinds)
        say(b"\1", 4)
        name = struct.unpack(">20xI", say(b"\1", 24))[0]
        file.read(name)
        # It has to understand screens of another size: -308.
        say(struct.pack(">BxHii", 2, 2, 0, -308), 0)
        say(struct.pack(">BxHHBxIHHHHI", 251, width, height, 1, 0, 0, 0, width, height, 0), 0)
        # Somebody has to look at it as long as it is there.
        self.second = line
