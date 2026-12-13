"""Package only audited, checksum-listed assets, never the workspace or caches."""

import argparse
import hashlib
import subprocess
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

OUT = Path("build/release")
CREDITS = ["CREDITS.md", "LICENSE", "geo/CDLA-Permissive-2.0.txt", "geo/README.md", "FORMAT.md"]


def digest(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def checked(manifest):
    files = [manifest]
    for line in Path(manifest).read_text().splitlines():
        signature, name = line.split(maxsplit=1)
        if digest(name) != signature:
            raise ValueError(f"{name} does not match {manifest}")
        files.append(name)
    return files


def package(name):
    paths = list(CREDITS)
    if name in ("scene", "complete"):
        paths.extend(checked("data/SHA256SUMS"))
    if name in ("inputs", "complete"):
        paths.extend(checked("geo/SHA256SUMS"))
        paths.extend(["landmarks/footprints.json", "landmarks/exclude.json"])
    if name == "complete":
        paths.extend(
            subprocess.check_output(["git", "ls-files", "-z"]).decode().strip("\0").split("\0")
        )
    OUT.mkdir(exist_ok=True, parents=True)
    archive = OUT / f"perth-{name}.zip"
    with ZipFile(archive, "w", allowZip64=True) as output:
        for filename in sorted(set(paths)):
            p = Path(filename)
            if not p.is_file() or p.is_symlink() or p.is_absolute() or ".." in p.parts:
                raise ValueError(filename)
            compressed = p.suffix in (".jpg", ".pbf", ".gz", ".tif")
            output.write(
                p,
                "PerthAerial/" + filename if name == "complete" else filename,
                compress_type=ZIP_STORED if compressed else ZIP_DEFLATED,
                compresslevel=None if compressed else 3,
            )
    with ZipFile(archive) as z:
        bad = z.testzip()
        if bad:
            raise ValueError(bad)
        print(archive, len(z.namelist()), "files, CRC passed.", flush=True)
    print(digest(archive), archive.name, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", choices=("scene", "inputs", "complete"))
    package(parser.parse_args().package)
