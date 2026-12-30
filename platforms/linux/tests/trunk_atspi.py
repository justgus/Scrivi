"""trunk_atspi.py — EP-070 S8 (SP-313, T-0976): the Trunk and a Mosaic over a REAL AT-SPI bus. Run by trunk_atspi.sh."""
import sys

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib  # noqa: E402

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print(f"FAIL: {what}")


def showing():
    """Every node on screen, the app's window down."""
    out = []

    def walk(node, depth=0):
        if node is None or depth > 16:
            return
        if depth > 1 and not node.get_state_set().contains(Atspi.StateType.SHOWING):
            return
        out.append(node)
        for i in range(node.get_child_count()):
            walk(node.get_child_at_index(i), depth + 1)

    desktop = Atspi.get_desktop(0)
    for i in range(desktop.get_child_count()):
        walk(desktop.get_child_at_index(i))
    return out


def settle(ms=1500):
    GLib.timeout_add(ms, lambda: (Atspi.event_quit(), False)[1])
    Atspi.event_main()


def named(nodes, name, role=None):
    return next((n for n in nodes if n.get_name() == name and (role is None or n.get_role() == role)), None)


def press(node):
    names = [Atspi.Action.get_action_name(node, i).lower() for i in range(Atspi.Action.get_n_actions(node))]
    return Atspi.Action.do_action(node, next(i for i, n in enumerate(names) if n in ("press", "toggle", "click")))


def read(nodes, what):
    """The children of the surface that hold no widget of their own: its objects or tiles, each with a name."""
    surface = next((n for n in nodes if n.get_name() == what and n.get_role() != Atspi.Role.CHECK_BOX and n.get_child_count() > 0), None)
    return [] if surface is None else [(c.get_name(), c.get_role_name()) for c in (surface.get_child_at_index(i) for i in range(surface.get_child_count()))]


def main():
    Atspi.init()
    nodes = showing()
    build = named(nodes, "Build a Mosaic", Atspi.Role.BUTTON)
    if build is None:
        print("FAIL: Build a Mosaic is not on the bus:", [(n.get_name(), n.get_role_name()) for n in nodes if n.get_name()][:60])
        return 1
    rests = read(nodes, "The Trunk")
    print("the Trunk:", rests)
    check(rests and all(name for name, _ in rests), "what rests in the Trunk is read by name")
    tabs = named(nodes, "The Trunk and its Mosaics")
    check(tabs is not None, "the tabs are named")
    mosaic = next((n for n in nodes if n.get_role() == Atspi.Role.CHECK_BOX and n.get_name() not in ("", "The Trunk")), None)
    check(mosaic is not None, "a Mosaic's tab is on the bus")
    if mosaic is None:
        return 1
    name = mosaic.get_name()
    press(mosaic)
    settle()
    nodes = showing()
    begin = named(nodes, "Begin a Story", Atspi.Role.BUTTON)
    check(begin is not None, "Begin a Story is on the bus in the Mosaic")
    check(named(nodes, "Build a Mosaic", Atspi.Role.BUTTON) is None, "and Build a Mosaic is not")
    tiles = read(nodes, name)
    print("the Mosaic:", tiles)
    check(len([t for t in tiles if t[0]]) >= 2, "its tiles are read by name")
    if begin is not None:
        enabled = begin.get_state_set().contains(Atspi.StateType.ENABLED)
        check(enabled or begin.get_description() != "", "disabled, it says why")
        focused = []
        listener = Atspi.EventListener.new(lambda e: focused.append(e.source.get_name()) if e.detail1 == 1 else None)
        listener.register("object:state-changed:focused")
        if enabled:
            Atspi.Component.grab_focus(begin)
            settle(600)
            print("focus:", focused, begin.get_description())

    if failures:
        return 1
    print("trunk-atspi-ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
