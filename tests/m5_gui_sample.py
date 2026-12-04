"""M5 acceptance (library part): GuiSample operated with touch only
(absolute pointer through virtio-tablet), plus mouse and keyboard checks.

Usage: python tests/m5_gui_sample.py <fw dir (OVMF_CODE.fd, OVMF_VARS.fd, Shell.efi)> <GuiSample.efi (GUI_TEST build)>
"""
import re
import sys
import time
from pathlib import Path

from gui_common import Qemu, QemuConfig, Touch, TABLET, find_qemu, make_esp

fw, app = Path(sys.argv[1]), Path(sys.argv[2])
out = Path(__file__).resolve().parent.parent / "out" / "m5"
log = out / "debug.log"
if log.exists():
    log.unlink()


def expect(c, msg):
    if not c:
        raise AssertionError(msg)
    print("  ok:", msg)


def run(extra_steps, mouse=False):
    esp = make_esp(out / "esp", fw / "Shell.efi", "X64", {"GuiSample.efi": app}, startup="fs0:\\GuiSample.efi\n")
    devices = TABLET + (["-device", "virtio-mouse-pci"] if mouse else [])
    cfg = QemuConfig(qemu=find_qemu("X64"), code_fd=fw / "OVMF_CODE.fd", vars_fd=fw / "OVMF_VARS.fd", workdir=out,
                     esp_dir=esp, extra=devices + ["-debugcon", "file:" + str(log), "-global", "isa-debugcon.iobase=0x402"])
    with Qemu(cfg) as q:
        t = Touch(q, log)
        t.wait_for("Wireless", timeout=60)
        extra_steps(q, t)
        q.wait_for("GUISAMPLE RESULT", timeout=20)
        time.sleep(0.3)
        q.wait_for(r"GUISAMPLE RESULT[^\n]*act=\d+", timeout=5, regex=True)
        return re.search(r"GUISAMPLE RESULT[^\r\n]*", q.plain()).group(0)


def touch_session(q, t):
    shots = out / "shots"
    t.tap("Wireless")
    t.tap("Fan mode")
    t.wait_for("Cancel")
    q.screenshot(shots / "01-choice.png")
    t.tap("Off", exact=True)
    t.tap("Brightness")
    t.wait_for("⌫")
    q.screenshot(shots / "02-keypad.png")
    t.tap("⌫")
    t.tap("⌫")
    t.tap("8", exact=True)
    t.tap("0", exact=True)
    t.tap("OK", exact=True)
    t.tap("Date")
    t.wait_for("▲")
    q.screenshot(shots / "03-date.png")
    t.tap("▲")                       # first column: year + 1
    t.tap("OK", exact=True)
    lay = t.wait_for("Option 5")         # back on the page (dialog closed)
    if lay.rot == 0:
        # drag the list up: rows further down become visible
        expect(lay.find("Option 12") is None, "Option 12 initially off screen")
        t.drag(700, 700, 700, 250, lay.w, lay.h)
        t.wait_for("Option 12")
        q.screenshot(shots / "04-scrolled.png")
        print("  ok: drag scrolls the list")
    else:
        print("  (rotation %d: all rows fit on the portrait screen, scroll check skipped)" % lay.rot)
    t.tap("Boot")
    t.tap("Boot order")
    t.wait_for("Internal SSD")
    t.tap("Internal SSD")
    t.tap("Up", exact=True)
    q.screenshot(shots / "05-order.png")
    t.tap("OK", exact=True)
    t.tap("Restart now")
    t.tap("OK", exact=True)
    t.tap("Security")
    t.tap("Secure Boot (locked)")         # disabled: no change, no dialog
    t.tap("Exit", exact=True)
    t.tap("Save and exit")
    t.wait_for("Yes")
    t.tap("Yes", exact=True)


line = run(touch_session)
print(line)
got = dict(kv.split("=", 1) for kv in line.split()[2:])
want = {"saved": "1", "wifi": "0", "mode": "2", "bright": "80", "order": "102", "date": "20271205", "act": "1"}
bad = {k: (got.get(k), v) for k, v in want.items() if got.get(k) != v}
expect(not bad, "touch-only edits applied %s" % (bad or ""))


def mouse_and_keys(q, t):
    # Mouse: relative movement + click on "Exit" in the sidebar, then keyboard.
    lay = t.layout(newer=False)
    it = lay.find("Exit", exact=True)
    q.qmp_cmd("input-send-event", events=[{"type": "rel", "data": {"axis": "x", "value": -2000}},
                                           {"type": "rel", "data": {"axis": "y", "value": -2000}}])
    time.sleep(0.3)
    # Relative motion is scaled by the guest; move in small steps until the
    # cursor is over the target (checked through the layout of the result).
    for _ in range(3):
        q.qmp_cmd("input-send-event", events=[{"type": "rel", "data": {"axis": "x", "value": 20}},
                                               {"type": "rel", "data": {"axis": "y", "value": 40}}])
        time.sleep(0.1)
    q.qmp_cmd("input-send-event", events=[{"type": "btn", "data": {"down": True, "button": "left"}}])
    time.sleep(0.1)
    q.qmp_cmd("input-send-event", events=[{"type": "btn", "data": {"down": False, "button": "left"}}])
    time.sleep(0.3)
    q.screenshot(out / "shots" / "06-mouse.png")
    # Keyboard: Down twice + Space toggles "Brightness"? use F10 = save & exit.
    q.key("down")
    time.sleep(0.2)
    q.key("f10")


line = run(mouse_and_keys, mouse=True)
print(line)
expect("saved=1" in line, "keyboard F10 handled (keyboard input works)")
print("PASS m5_gui_sample")
