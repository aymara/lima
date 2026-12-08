# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Check that the LIMA plugin DLLs of the installed wheel can be loaded."""
import ctypes
import os
import sys

import aymaralima  # noqa: F401  (runs delvewheel's DLL directory patch)

site_packages = os.path.dirname(os.path.dirname(aymaralima.__file__))
libs = os.path.join(site_packages, "aymara.libs")
names = sorted(n for n in os.listdir(libs) if n.lower().startswith("lima-"))
print(len(names), "LIMA DLLs in", libs, "; analysisdumpers present:",
      "lima-lp-analysisdumpers.dll" in names)
for n in names[:3] + ["lima-lp-analysisdumpers.dll"]:
    try:
        ctypes.WinDLL(os.path.join(libs, n))
        print("OK  ", n)
    except OSError as e:
        print("FAIL", n, e)
sys.stdout.flush()
