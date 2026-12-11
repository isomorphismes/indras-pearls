"""Exercise the Maskit slider through Android touch and inspect displayed RGB."""

import hashlib
from pathlib import Path
import re
import subprocess
import sys
import time


PACKAGE = "org.isomorphisms.indraspearls"
TAG = "IndrasPearls"


def run(*args, output=None):
    return subprocess.run(
        args, stdout=output if output else subprocess.PIPE,
        check=True, timeout=75,
    ).stdout


def adb(*args, output=None):
    return run("adb", *args, output=output)


def logs():
    return adb("logcat", "-d", "-s", f"{TAG}:I").decode(errors="replace")


def wait_for(predicate, description):
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(0.15)
    raise AssertionError(description)


def screenshot(path):
    with path.open("wb") as sink:
        adb("exec-out", "screencap", "-p", output=sink)


def visible_picture(path, width, height):
    # Sample the actual image, excluding the switch, slider and window edges.
    return run("convert", str(path), "-crop",
               f"{width}x{height // 2}+0+{height // 4}", "+repage",
               "-alpha", "off", "-depth", "8", "rgb:-")


def tap(x, y):
    adb("shell", "input", "touchscreen", "tap", str(x), str(y))


def exercise_feedback(output, width, height):
    size = min(max(height // 14, 38), 72, width // 9)
    middle = width // 2
    slider_y = height - height // 10 - 28

    def capture(levels, sphere, scene, name, previous=None):
        expected = (f"Schottky frame submitted: levels={levels} sphere={sphere} "
                    f"scene={scene} size={width}x{height}")
        wait_for(lambda: expected in logs(), f"no feedback submission for {name}")
        path = output / f"feedback-{name}.png"

        def show():
            screenshot(path)
            picture = visible_picture(path, width, height)
            if len(set(picture)) < 16 or picture == previous:
                return None
            return picture

        return wait_for(show, f"no changed feedback picture for {name}")

    tap(middle, 14 + size + size // 2)
    plane = capture(20, 0, 0, "twenty")
    tap(24, slider_y)
    two_levels = capture(2, 0, 0, "two", plane)
    tap(width - 12 - size // 2, 8 + size // 2)
    sphere = capture(2, 1, 0, "sphere", two_levels)
    tap(12 + size // 2, 8 + size // 2)
    _ = capture(2, 1, 1, "tangent", sphere)


def test(apk, output):
    apk_digest = hashlib.sha256(apk.read_bytes()).hexdigest()
    (output / "apk-sha256.txt").write_text(f"{apk_digest}\n")
    if "Success" not in adb("install", "-r", str(apk)).decode():
        raise AssertionError("signed test APK installation failed")
    adb("shell", "cmd", "window", "user-rotation", "lock", "0")
    adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
    adb("shell", "wm", "dismiss-keyguard")
    adb("shell", "setprop", "debug.indras.gpu_probe", "0")
    adb("shell", "am", "force-stop", PACKAGE)
    adb("logcat", "-c")
    adb("shell", "am", "start", "-W", "-n", f"{PACKAGE}/android.app.NativeActivity")
    ready = re.compile(r"original dgulotta/kleinian raster ready:.* size=(\d+)x(\d+)")
    width, height = map(int, wait_for(lambda: ready.search(logs()),
                            "launcher produced no original frame").groups())
    if height <= width:
        raise AssertionError(f"expected portrait, got {width}x{height}")
    pid = adb("shell", "pidof", PACKAGE).strip()
    if not pid:
        raise AssertionError("launcher process disappeared")

    def capture(index, filename, previous_count):
        event = f"Maskit frame submitted: slider_index={index} size={width}x{height} "
        wait_for(lambda: logs().count(event) > previous_count,
                 f"Maskit did not submit a new slider frame for {index}")
        file = output / filename
        marker_x = 24 + (width - 48) * index // 200

        def marker_present():
            screenshot(file)
            raw = run("convert", str(file), "-crop",
                      f"1x1+{marker_x}+{height - height // 10 - 25}", "+repage",
                      "-alpha", "off", "-depth", "8", "rgb:-")
            return (len(raw) == 3 and raw[0] < 100 and
                    160 < raw[1] < 210 and raw[2] > 224)

        wait_for(marker_present, f"compositor did not present slider index {index}")
        return visible_picture(file, width, height)

    tap(width // 2, 25)
    baseline = capture(0, "maskit-zero.png", 0)
    start_events = logs().count("Maskit frame submitted: slider_index=0 ")
    tap(width // 2, height - height // 10 - 28)
    midpoint = capture(100, "maskit-midpoint.png", 0)
    tap(24, height - height // 10 - 28)
    returned = capture(0, "maskit-return.png", start_events)
    if not baseline or len(baseline) != len(midpoint) or returned != baseline:
        raise AssertionError("returning the slider to its first value changed the decoded picture")
    differing_channels = sum(a != b for a, b in zip(baseline, midpoint))
    if (differing_channels < len(baseline) // 200 or len(set(baseline)) < 16
            or len(set(midpoint)) < 16):
        raise AssertionError("blank or inert Maskit picture in the control-free rectangle")
    tap(width // 2, 25)
    # The next screenshot must show the original controls and point raster.
    restored = output / "original-restored.png"

    def original_shown():
        screenshot(restored)
        raw = visible_picture(restored, width, height)
        return raw.count(b"\xff\xff\xff") > len(raw) // 12

    wait_for(original_shown, "mode switch did not return to the original raster")
    tap(width // 2, 25)

    def maskit_shown_again():
        screenshot(output / "maskit-reopened.png")
        return visible_picture(output / "maskit-reopened.png", width, height) == baseline

    wait_for(maskit_shown_again, "reopened Maskit did not retain the last setting")
    exercise_feedback(output, width, height)
    if adb("shell", "pidof", PACKAGE).strip() != pid:
        raise AssertionError("app restarted during the slider session")
    (output / "result.tsv").write_text(
        f"sequence\t0/100/0\nviewport\t{width}x{height}\n"
        f"differing_rgb_channels\t{differing_channels}\n"
        "zero_return_rgb\tidentical\nfeedback\t20/2/sphere/next\nprocess\tunchanged\n"
    )


if __name__ == "__main__":
    apk_path, output_path = map(Path, sys.argv[1:])
    output_path.mkdir(parents=True, exist_ok=True)
    try:
        test(apk_path, output_path)
    finally:
        (output_path / "session.log").write_text(logs())
        adb("shell", "cmd", "window", "user-rotation", "free")
