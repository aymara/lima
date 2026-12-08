# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Summarize the content of a wheel: top-level dirs counts and key files."""
import collections
import sys
import zipfile

z = zipfile.ZipFile(sys.argv[1])
names = z.namelist()
print(len(names), "entries")
counts = collections.Counter(
    "/".join(n.split("/")[:2]) if n.count("/") > 1 else n.split("/")[0] for n in names
)
for k, v in sorted(counts.items()):
    print(f"{v:5d}  {k}")
for n in names:
    if n.endswith((".pyd", ".py")) or "limabinding" in n:
        print("   ", n)
libs = [i for i in z.infolist() if i.filename.startswith("aymara.libs/")]
print("aymara.libs:", len(libs), "files,",
      round(sum(i.file_size for i in libs) / 2**20), "MB uncompressed")
for i in sorted(libs, key=lambda i: -i.file_size):
    name = i.filename.split("/")[-1]
    if not name.startswith("lima-"):
        print(f"   {i.file_size / 2**20:7.1f} MB  {name}")
