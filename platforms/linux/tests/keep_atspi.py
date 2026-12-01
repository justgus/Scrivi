"""keep_atspi.py — EP-066 SP-255 (live pass, user 2026-12-01): the Keep over a REAL AT-SPI bus, as Orca follows it.

After Orca's Actions list closed, focus came back to the Keep SURFACE, so Orca's next Orca+Shift+A offered only the surface's
"Set the focus". This drives the same return — focus leaves the Keep and comes back — and checks the focus event Orca follows
last names the selected Folio. Run by keep_atspi.sh (its own D-Bus session and Xvfb display).
"""
import ctypes
import ctypes.util
import sys

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib  # noqa: E402

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print(f"FAIL: {what}")


def walk(node, out, depth=0):
    if node is None or depth > 16:
        return out
    out.append(node)
    for i in range(node.get_child_count()):
        walk(node.get_child_at_index(i), out, depth + 1)
    return out


class X:
    """Just enough libX11 (ctypes — nothing installed) to move the X input focus, as a window opening and closing does.
    Xvfb runs no window manager, so this is what makes the Keep's window active, then not, then active again."""

    def __init__(self):
        self.x = ctypes.CDLL(ctypes.util.find_library("X11"))
        self.x.XOpenDisplay.restype = ctypes.c_void_p
        self.x.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
        self.x.XDefaultRootWindow.restype = ctypes.c_ulong
        self.x.XQueryTree.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
                                      ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.POINTER(ctypes.c_ulong)),
                                      ctypes.POINTER(ctypes.c_uint)]
        self.x.XFetchName.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_char_p)]
        self.x.XSetInputFocus.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
        self.x.XFlush.argtypes = [ctypes.c_void_p]
        self.d = self.x.XOpenDisplay(None)
        self.root = self.x.XDefaultRootWindow(self.d)

    def window(self, title):
        root, parent, kids, n = ctypes.c_ulong(), ctypes.c_ulong(), ctypes.POINTER(ctypes.c_ulong)(), ctypes.c_uint()
        self.x.XQueryTree(self.d, self.root, ctypes.byref(root), ctypes.byref(parent), ctypes.byref(kids), ctypes.byref(n))
        for i in range(n.value):
            name = ctypes.c_char_p()
            if self.x.XFetchName(self.d, kids[i], ctypes.byref(name)) and name.value == title.encode():
                return kids[i]
        return None

    def focus(self, window):
        self.x.XSetInputFocus(self.d, window, 2, 0)   # RevertToParent, CurrentTime
        self.x.XFlush(self.d)


def settle(ms=800):
    GLib.timeout_add(ms, lambda: (Atspi.event_quit(), False)[1])
    Atspi.event_main()


def main():
    Atspi.init()
    desktop = Atspi.get_desktop(0)
    nodes = []
    for i in range(desktop.get_child_count()):
        walk(desktop.get_child_at_index(i), nodes)
    surface = next((n for n in nodes if n.get_name() == "The Keep" and n.get_role() == Atspi.Role.FILLER), None)
    begin = next((n for n in nodes if n.get_name() == "Begin a Story" and n.get_role() == Atspi.Role.BUTTON), None)
    if surface is None or begin is None:
        print("FAIL: the Keep's surface or Begin a Story is not on the bus")
        return 1
    folios = [surface.get_child_at_index(i) for i in range(surface.get_child_count())]
    check(len(folios) >= 1, f"the Keep has Folios on the bus ({len(folios)})")

    focused = []

    def on_focus(event):
        if event.detail1 == 1:
            focused.append((event.source.get_name(), event.source.get_role()))

    listener = Atspi.EventListener.new(on_focus)
    listener.register("object:state-changed:focused")

    x = X()
    keep = x.window("Inkwyn")
    check(keep is not None, "the Keep's X window is found")
    if keep is None:
        return 1
    x.focus(keep)   # the Keep's window active
    settle()
    # Into the Keep, then Tab: a Folio is selected and focused.
    Atspi.Component.grab_focus(surface)
    settle()
    Atspi.generate_keyboard_event(0xFF09, None, Atspi.KeySynthType.SYM)   # Tab
    settle()
    check(focused and focused[-1][1] == Atspi.Role.BUTTON, f"Tab lands on a Folio: {focused[-1:]}")
    folio = focused[-1][0] if focused else None

    # Another window takes the focus (Orca's Actions list opening), then gives it back (closing) — the window activates
    # again and Qt restores focus to the Keep itself.
    x.focus(x.root)
    settle()
    x.focus(keep)
    settle()
    check(focused and focused[-1] == (folio, Atspi.Role.BUTTON),
          f"focus coming back to the Keep lands on the selected Folio {folio!r}, not the surface: {focused[-3:]}")

    if failures:
        return 1
    print("keep-atspi-ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
