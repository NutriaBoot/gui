"""Touch-test helpers for GuiPkg-based UIs on QEMU.

GUI test builds (PcdGuiLayoutLog=TRUE) print the rectangles of interactive
widgets on the debug port:
    GUILAYOUT BEGIN <w> <h> <rotation>
    GUILAYOUT <x> <y> <w> <h> <disabled> <text>
    GUILAYOUT END
Tests find a widget by its text and tap its center through QEMU's
absolute pointer (virtio-tablet), i.e. without any keyboard input.
"""
import re
import sys
import time
from pathlib import Path

SETUP_SCRIPTS = Path(__file__).resolve().parent.parent.parent / "edk2-setup" / "scripts"
sys.path.insert(0, str(SETUP_SCRIPTS))
from qemu_harness import Qemu, QemuConfig, find_qemu, make_esp  # noqa: E402,F401

TABLET = ["-device", "virtio-tablet-pci"]


class Layout:
    def __init__(self, w, h, rot, items):
        self.w, self.h, self.rot, self.items = w, h, rot, items
        self.focus = None            # (x, y, w, h) of the keyboard focus

    def focused(self):
        """The logged widget that has the keyboard focus, or None."""
        if self.focus is None:
            return None
        for it in self.items:
            if (it["x"], it["y"], it["w"], it["h"]) == self.focus:
                return it
        return None

    def find(self, text, exact=False):
        for it in self.items:
            if (it["text"] == text) if exact else (text in it["text"]):
                return it
        return None


def parse_layouts(log_path):
    if not Path(log_path).exists():
        return []
    out, cur = [], None
    for ln in Path(log_path).read_text(encoding="utf-8", errors="replace").splitlines():
        if ln.startswith("GUILAYOUT BEGIN"):
            p = ln.split()
            cur = Layout(int(p[2]), int(p[3]), int(p[4]), [])
        elif ln.startswith("GUILAYOUT END"):
            if cur is not None:
                out.append(cur)
            cur = None
        elif ln.startswith("GUILAYOUT FOCUS") and cur is not None:
            cur.focus = tuple(int(v) for v in ln.split()[2:6])
        elif ln.startswith("GUILAYOUT ") and cur is not None:
            m = re.match(r"GUILAYOUT (-?\d+) (-?\d+) (\d+) (\d+) (\d) ?(.*)$", ln)
            if m:
                x, y, w, h, d, t = m.groups()
                t = re.sub(r"\\u([0-9a-fA-F]{4})", lambda mm: chr(int(mm.group(1), 16)), t)
                cur.items.append({"x": int(x), "y": int(y), "w": int(w), "h": int(h), "disabled": d == "1", "text": t})
    return out


class Touch:
    def __init__(self, q: Qemu, debug_log: Path):
        self.q = q
        self.log = Path(debug_log)
        self.seen = 0

    def layout(self, timeout=10.0, newer=True):
        """Return the latest layout (waiting for a new one when newer=True)."""
        t0 = time.time()
        while time.time() - t0 < timeout:
            ls = parse_layouts(self.log)
            if ls and (not newer or len(ls) > self.seen):
                self.seen = len(ls)
                return ls[-1]
            time.sleep(0.15)
        ls = parse_layouts(self.log)
        if ls:
            self.seen = len(ls)
            return ls[-1]
        raise TimeoutError("no GUILAYOUT on the debug port")

    def wait_for(self, text, timeout=10.0):
        t0 = time.time()
        while time.time() - t0 < timeout:
            ls = parse_layouts(self.log)
            if ls and ls[-1].find(text) is not None:
                self.seen = len(ls)
                return ls[-1]
            time.sleep(0.15)
        raise TimeoutError("widget %r not in layout; last: %r" % (
            text, [i["text"] for i in (parse_layouts(self.log) or [Layout(0, 0, 0, [])])[-1].items]))

    def tap_xy(self, x, y, w, h, hold=0.06):
        ax = int(x * 32767 / max(w - 1, 1))
        ay = int(y * 32767 / max(h - 1, 1))
        self.q.qmp_cmd("input-send-event", events=[
            {"type": "abs", "data": {"axis": "x", "value": ax}},
            {"type": "abs", "data": {"axis": "y", "value": ay}},
            {"type": "btn", "data": {"down": True, "button": "left"}}])
        time.sleep(hold)
        # Include the position so QEMU routes the release to the tablet
        # (a bare button event may go to another pointer device).
        self.q.qmp_cmd("input-send-event", events=[
            {"type": "abs", "data": {"axis": "x", "value": ax}},
            {"type": "abs", "data": {"axis": "y", "value": ay}},
            {"type": "btn", "data": {"down": False, "button": "left"}}])
        time.sleep(0.4)

    def drag(self, x0, y0, x1, y1, w, h, steps=10):
        def ev(x, y, down=None):
            e = [{"type": "abs", "data": {"axis": "x", "value": int(x * 32767 / max(w - 1, 1))}},
                 {"type": "abs", "data": {"axis": "y", "value": int(y * 32767 / max(h - 1, 1))}}]
            if down is not None:
                e.append({"type": "btn", "data": {"down": down, "button": "left"}})
            self.q.qmp_cmd("input-send-event", events=e)
        ev(x0, y0, True)
        time.sleep(0.2)              # finger rests before moving
        for i in range(1, steps + 1):
            time.sleep(0.08)
            ev(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps)
        time.sleep(0.15)
        ev(x1, y1, False)
        time.sleep(0.3)

    def tap(self, text, timeout=10.0, exact=False):
        lay = self.wait_for(text, timeout)
        it = lay.find(text, exact)
        cx, cy = it["x"] + it["w"] // 2, it["y"] + it["h"] // 2
        pw, ph = (lay.w, lay.h) if lay.rot in (0, 180) else (lay.h, lay.w)
        px, py = self.to_phys(cx, cy, lay)
        self.tap_xy(px, py, pw, ph)
        return it

    @staticmethod
    def to_phys(x, y, lay):
        pw = lay.w if lay.rot in (0, 180) else lay.h
        ph = lay.h if lay.rot in (0, 180) else lay.w
        if lay.rot == 90:
            return pw - 1 - y, x
        if lay.rot == 180:
            return pw - 1 - x, ph - 1 - y
        if lay.rot == 270:
            return y, ph - 1 - x
        return x, y
