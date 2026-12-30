"""Assemble the native-only ARM probe before signing, then audit the final APK."""
import argparse
from pathlib import Path
import shutil
import sys
from zipfile import BadZipFile, ZIP_STORED, ZipFile

LIBRARY = "lib/armeabi-v7a/libindras_pearls.so"


def check_entries(entries, libraries):
    if len(entries) != len(set(entries)):
        raise ValueError("duplicate archive entries")
    if "AndroidManifest.xml" not in entries:
        raise ValueError("missing AndroidManifest.xml")
    for name in entries:
        if name.lower().endswith(".dex"):
            raise ValueError(f"unexpected DEX: {name}")
    actual = {entry for entry in entries
              if not entry.endswith("/") and
              (entry.startswith("lib/") or entry.lower().endswith(".so"))}
    if actual != libraries:
        raise ValueError(f"unexpected native library set: {sorted(actual)}")


def unique_input(root, pattern):
    matches = [item for item in root.glob(pattern) if item.is_file()]
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {pattern}, found {matches}")
    return matches[0]


def assemble(intermediates, output):
    # Use the application's own processed manifest/resources and ICK+NDK
    # output. No signed APK is altered and no DEX file is stripped.
    resources = unique_input(intermediates, "*/debug/processDebugResources/**/*.ap_")
    library = unique_input(intermediates, "merged_native_libs/debug/**/" + LIBRARY)
    with ZipFile(resources) as package:
        check_entries(package.namelist(), set())
    with output.open("xb") as destination, resources.open("rb") as source:
        shutil.copyfileobj(source, destination)
    with ZipFile(output, "a") as package:
        package.write(library, LIBRARY, compress_type=ZIP_STORED)


def verify(apk, listing):
    with ZipFile(apk) as package:
        entries = package.namelist()
        check_entries(entries, {LIBRARY})
        corrupt = package.testzip()
        if corrupt is not None:
            raise ValueError(f"damaged APK entry: {corrupt}")
    listing.write_text("".join(name + "\n" for name in entries), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("operation", choices=["assemble", "verify"])
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        (assemble if args.operation == "assemble" else verify)(args.source, args.output)
    except (OSError, ValueError, BadZipFile) as error:
        sys.exit(f"native APK {args.operation} failed: {error}")


if __name__ == "__main__":
    main()
