"""Check the actual packaging and validation entry points with synthetic ZIPs."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from zipfile import ZipFile

from native_apk import LIBRARY

CHECKER = Path(__file__).with_name("native_apk.py")


class NativeApk(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.resources = self.root / "processed_res/debug/processDebugResources/out/resources-debug.ap_"
        self.resources.parent.mkdir(parents=True)
        with ZipFile(self.resources, "w") as package:
            package.writestr("AndroidManifest.xml", b"manifest")
            package.writestr("resources.arsc", b"resources")
        self.library = self.root / "merged_native_libs/debug/merge/out" / LIBRARY
        self.library.parent.mkdir(parents=True)
        self.library.write_bytes(b"native fixture")
        self.apk = self.root / "application.apk"
        self.listing = self.root / "entries.txt"

    def invoke(self, operation, source, output, failure=None):
        result = subprocess.run([sys.executable, CHECKER, operation, source, output],
                                capture_output=True, text=True)
        if failure is None:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertTrue(output.is_file())
        else:
            self.assertEqual(result.returncode, 1)
            self.assertIn(failure, result.stderr)
            self.assertFalse(output.exists())

    def test_only_native_payload(self):
        self.invoke("assemble", self.root, self.apk)
        self.invoke("verify", self.apk, self.listing)
        self.assertIn(LIBRARY, self.listing.read_text().splitlines())
        with ZipFile(self.apk) as package:
            self.assertEqual(package.read(LIBRARY), self.library.read_bytes())

    def test_unexpected_payload(self):
        self.invoke("assemble", self.root, self.apk)
        for extra in ("classes.dex", "classes2.dex", "assets/other.dex",
                      "lib/arm64-v8a/libindras_pearls.so", "lib/armeabi-v7a/other.so"):
            with self.subTest(extra=extra):
                modified = self.root / "modified.apk"
                modified.write_bytes(self.apk.read_bytes())
                with ZipFile(modified, "a") as package:
                    package.writestr(extra, b"unexpected")
                self.invoke("verify", modified, self.listing,
                            "unexpected DEX" if extra.endswith(".dex") else "unexpected native")

    def test_refuse_dex_before_assembly(self):
        with ZipFile(self.resources, "a") as package:
            package.writestr("classes.dex", b"generated R classes")
        self.invoke("assemble", self.root, self.apk, "unexpected DEX")

    def test_missing_or_unreadable(self):
        self.invoke("verify", self.apk, self.listing, "No such file")
        self.apk.write_bytes(b"invalid archive")
        self.invoke("verify", self.apk, self.listing, "not a zip file")
        self.invoke("verify", self.resources, self.listing, "unexpected native")


if __name__ == "__main__":
    unittest.main()
