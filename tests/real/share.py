"""Asks the portal of the desktop to share a screen, as a browser does: share.py <file for one picture>

It ends with 0 and has written the picture when a screen was shared, and with 3 when the person did not want that.
"""

import random
import subprocess
import sys

import gi

gi.require_version("Gio", "2.0")
from gi.repository import Gio, GLib  # noqa: E402

PORTAL = "org.freedesktop.portal.Desktop"
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
portal = Gio.DBusProxy.new_sync(bus, Gio.DBusProxyFlags.NONE, None, PORTAL, "/org/freedesktop/portal/desktop",
                                "org.freedesktop.portal.ScreenCast")


def ask(method, before, options):
    """The answer comes later, as a signal of an object that has the name that we choose."""
    loop, said = GLib.MainLoop(), []
    token = f"luminus{random.randrange(1 << 30)}"
    sender = bus.get_unique_name()[1:].replace(".", "_")

    def on_answer(_bus, _sender, _path, _interface, _signal, answer):
        said.extend(answer.unpack())
        loop.quit()

    path = f"/org/freedesktop/portal/desktop/request/{sender}/{token}"
    watch = bus.signal_subscribe(PORTAL, "org.freedesktop.portal.Request", "Response", path, None, 0, on_answer)
    kinds = "(" + "".join(kind for kind, _value in before) + "a{sv})"
    options["handle_token"] = GLib.Variant("s", token)
    values = tuple(value for _kind, value in before)
    portal.call_sync(method, GLib.Variant(kinds, (*values, options)), Gio.DBusCallFlags.NONE, 60000)
    GLib.timeout_add_seconds(60, loop.quit)
    loop.run()
    bus.signal_unsubscribe(watch)
    if not said:
        sys.exit(f"{method}: no answer")
    if said[0] != 0:
        print(f"{method}: not wanted ({said[0]})")
        sys.exit(3)
    return said[1]


session = ask("CreateSession", [], {"session_handle_token": GLib.Variant("s", "trial")})["session_handle"]
ask("SelectSources", [("o", session)], {"types": GLib.Variant("u", 1), "cursor_mode": GLib.Variant("u", 2)})
streams = ask("Start", [("o", session), ("s", "")], {})["streams"]
number = streams[0][0]
_answer, files = portal.call_with_unix_fd_list_sync(
    "OpenPipeWireRemote", GLib.Variant("(oa{sv})", (session, {})), Gio.DBusCallFlags.NONE, 10000, None)
file = files.get(0)
subprocess.run(["gst-launch-1.0", "-q", "pipewiresrc", f"fd={file}", f"path={number}", "num-buffers=3", "!",
                "videoconvert", "!", "video/x-raw,format=RGB", "!", "filesink", f"location={sys.argv[1]}"],
               pass_fds=[file], check=True, timeout=60)
