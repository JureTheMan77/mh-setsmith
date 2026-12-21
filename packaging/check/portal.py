#!/usr/bin/env python3
# Stands in for the desktop portal: tells programs that the desktop is dark, and turns it light or dark again on SIGUSR1.
import signal

from gi.repository import Gio, GLib

PATH = "/org/freedesktop/portal/desktop"
APPEARANCE = "org.freedesktop.appearance"
KEY = "color-scheme"
DARK, LIGHT = 1, 2
INTERFACES = """<node>
  <interface name="org.freedesktop.portal.Settings">
    <method name="ReadAll"><arg type="as" direction="in"/><arg type="a{sa{sv}}" direction="out"/></method>
    <signal name="SettingChanged"><arg type="s"/><arg type="s"/><arg type="v"/></signal>
  </interface>
  <interface name="org.freedesktop.portal.FileChooser"><property name="version" type="u" access="read"/></interface>
</node>"""

scheme = DARK
bus = None


def read_all(connection, sender, path, interface, method, parameters, invocation):
    invocation.return_value(GLib.Variant("(a{sa{sv}})", ({APPEARANCE: {KEY: GLib.Variant("u", scheme)}},)))


def version(connection, sender, path, interface, name):
    return GLib.Variant("u", 4)


def offer(connection, name):
    global bus
    bus = connection
    for interface in Gio.DBusNodeInfo.new_for_xml(INTERFACES).interfaces:
        connection.register_object(PATH, interface, read_all, version, None)


def switch():
    global scheme
    scheme = LIGHT if scheme == DARK else DARK
    bus.emit_signal(None, PATH, "org.freedesktop.portal.Settings", "SettingChanged",
                    GLib.Variant("(ssv)", (APPEARANCE, KEY, GLib.Variant("u", scheme))))
    return GLib.SOURCE_CONTINUE


GLib.unix_signal_add(GLib.PRIORITY_DEFAULT, signal.SIGUSR1, switch)
Gio.bus_own_name(Gio.BusType.SESSION, "org.freedesktop.portal.Desktop", Gio.BusNameOwnerFlags.NONE, offer, None, None)
GLib.MainLoop().run()
