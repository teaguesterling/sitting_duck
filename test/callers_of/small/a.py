from events import emit as g
import events as e
import audit


def via_alias():
    g("x")


def via_module():
    e.emit("x")


def homonym():
    audit.emit("x")
