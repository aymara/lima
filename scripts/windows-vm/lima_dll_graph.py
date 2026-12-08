# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Split the LIMA DLLs of an install's bin/ into those imported by other DLLs
(libraries) and those imported by none (leaf plugins)."""
import os
import sys

import pefile

bindir = sys.argv[1]
names = [
    n
    for n in os.listdir(bindir)
    if n.lower().startswith("lima-") and n.lower().endswith(".dll")
]
imported = set()
for n in names:
    pe = pefile.PE(os.path.join(bindir, n), fast_load=True)
    pe.parse_data_directories(
        directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]]
    )
    for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        imported.add(entry.dll.decode().lower())
leaves = sorted(n for n in names if n.lower() not in imported)
libs = sorted(n for n in names if n.lower() in imported)
print(len(libs), "imported:", " ".join(libs))
print(len(leaves), "leaves:", " ".join(leaves))
