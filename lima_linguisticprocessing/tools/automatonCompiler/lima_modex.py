#!/usr/bin/env python3

# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Pack, install, list and remove LIMA ModEx packages.

A ModEx package is a directory named after the ModEx, holding its
configuration file and its resources (compiled rules, models...):

    Twitter/
        Twitter-modex.xml
        resources/
            Twitter/
                Twitter-ud.bin

LIMA finds the installed packages at run time, without any change to its
configuration: the packages of $XDG_DATA_HOME/lima/modex
(~/.local/share/lima/modex by default) and the ones of the directories of the
LIMA_MODEX environment variable. For each media it has resources for (a
"resources-<media>" module: the rules being compiled for a media, an
"ud-<lang>" media needs its own module, "resources-ud" is only for the "ud"
media), the entity types, process units and resources of a
package are added to the ones of the media, and the pipelines declared in its
"pipelines" module are created. See the "Writing a ModEx" guide of the LIMA
documentation.

Command line:

    lima_modex.py pack Twitter [-o Twitter.zip]   check and zip a package
    lima_modex.py check Twitter                   only check it
    lima_modex.py install Twitter.zip | Twitter   install a package
    lima_modex.py list                            installed packages
    lima_modex.py remove Twitter                  remove a package

To compile the rules of a package before packing it, make LIMA find its
configuration file through LIMA_MODEX:

    LIMA_MODEX=$PWD/Twitter compile-rules --language=ud \\
        --modex=Twitter-modex.xml -oTwitter/resources/Twitter/Twitter-ud.bin \\
        Twitter-ud.rules

This script only needs the standard library.
"""

import argparse
import os
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path


def modex_home() -> Path:
    """The directory of the installed packages, as LIMA computes it:
    $XDG_DATA_HOME/lima/modex, else ~/.local/share/lima/modex."""
    prefix = os.environ.get("XDG_DATA_HOME") or os.path.join(
        os.path.expanduser("~"), ".local", "share"
    )
    return Path(prefix) / "lima" / "modex"


def config_file(package: Path) -> Path:
    return package / f"{package.name}-modex.xml"


def check(package: Path) -> list:
    """The problems of the package directory (an empty list if it is
    valid). Missing resources are problems: LIMA would fail to load them."""
    if not package.is_dir():
        return [f"{package} is not a directory"]
    conf = config_file(package)
    if not conf.is_file():
        return [f"no {conf.name} in {package}"]
    try:
        root = ET.parse(conf).getroot()
    except ET.ParseError as e:
        return [f"{conf}: {e}"]
    problems = []
    modules = {m.get("name"): m for m in root.iter("module")}
    resources = [name for name in modules if name.startswith("resources-")]
    if not resources:
        problems.append(
            f"{conf.name}: no resources-<media> module: the package would"
            " not be used for any media"
        )
    for name in resources:
        for param in modules[name].iter("param"):
            value = param.get("value", "")
            if (
                param.get("key") == "rules"
                and value
                and not (package / "resources" / value).is_file()
            ):
                problems.append(
                    f"{conf.name}, module {name}: rules {value} not found in"
                    f" {package / 'resources'}"
                )
    if "pipelines" in modules:
        for group in modules["pipelines"].iter("group"):
            keys = {p.get("key") for p in group.iter("param")}
            lists = {lst.get("name") for lst in group.iter("list")}
            if "base" not in keys or "units" not in lists:
                problems.append(
                    f"{conf.name}: pipeline {group.get('name')} needs a 'base'"
                    " param and a 'units' list"
                )
    return problems


def report(package: Path) -> bool:
    problems = check(package)
    for problem in problems:
        print(f"error: {problem}", file=sys.stderr)
    return not problems


def pack(package: Path, output: Path) -> int:
    package = package.resolve()
    if not report(package):
        return 1
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(package.rglob("*")):
            if path.is_file():
                archive.write(path, Path(package.name) / path.relative_to(package))
    print(f"{output}: package {package.name}")
    return 0


def install(source: Path, force: bool) -> int:
    with tempfile.TemporaryDirectory() as tmp:
        if source.is_file():
            with zipfile.ZipFile(source) as archive:
                for name in archive.namelist():
                    target = (Path(tmp) / name).resolve()
                    if not target.is_relative_to(Path(tmp).resolve()):
                        print(f"error: {source}: unsafe path {name}", file=sys.stderr)
                        return 1
                archive.extractall(tmp)
            entries = [p for p in Path(tmp).iterdir() if p.is_dir()]
            if len(entries) != 1:
                print(
                    f"error: {source} must hold a single directory, the package",
                    file=sys.stderr,
                )
                return 1
            package = entries[0]
        else:
            package = source.resolve()
        if not report(package):
            return 1
        target = modex_home() / package.name
        if target.exists() and target.resolve() == package:
            print(f"{package.name} is already installed in {target}")
            return 0
        if target.exists():
            if not force:
                print(
                    f"error: {target} already exists (use -f to replace it)",
                    file=sys.stderr,
                )
                return 1
            shutil.rmtree(target)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(package, target)
    print(f"{package.name} installed in {target}")
    return 0


def installed() -> list:
    home = modex_home()
    if not home.is_dir():
        return []
    return sorted(p for p in home.iterdir() if config_file(p).is_file())


def list_packages() -> int:
    for package in installed():
        root = ET.parse(config_file(package)).getroot()
        media = sorted(
            m.get("name")[len("resources-") :]
            for m in root.iter("module")
            if m.get("name", "").startswith("resources-")
        )
        pipelines = sorted(
            g.get("name")
            for m in root.iter("module")
            if m.get("name") == "pipelines"
            for g in m.iter("group")
        )
        line = f"{package.name}\tmedia: {', '.join(media)}"
        if pipelines:
            line += f"\tpipelines: {', '.join(pipelines)}"
        print(line)
    return 0


def remove(name: str) -> int:
    target = modex_home() / name
    if not config_file(target).is_file():
        print(f"error: no package {name} in {modex_home()}", file=sys.stderr)
        return 1
    shutil.rmtree(target)
    print(f"{name} removed")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Pack, install, list and remove LIMA ModEx packages "
        f"(installed in {modex_home()})."
    )
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("pack", help="check and zip a package directory")
    p.add_argument("package", type=Path)
    p.add_argument(
        "-o", "--output", type=Path, help="the archive (default: <package name>.zip)"
    )
    p = commands.add_parser("check", help="check a package directory")
    p.add_argument("package", type=Path)
    p = commands.add_parser("install", help="install a package (zip or directory)")
    p.add_argument("source", type=Path)
    p.add_argument(
        "-f",
        "--force",
        action="store_true",
        help="replace an installed package of the same name",
    )
    commands.add_parser("list", help="list the installed packages")
    p = commands.add_parser("remove", help="remove an installed package")
    p.add_argument("name")
    args = parser.parse_args()

    if args.command == "pack":
        output = args.output or Path(f"{args.package.resolve().name}.zip")
        return pack(args.package, output)
    if args.command == "check":
        if report(args.package):
            print(f"{args.package.resolve().name}: OK")
            return 0
        return 1
    if args.command == "install":
        return install(args.source, args.force)
    if args.command == "list":
        return list_packages()
    return remove(args.name)


if __name__ == "__main__":
    sys.exit(main())
