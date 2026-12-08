# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

import re
import sys
import zipfile

z = zipfile.ZipFile(sys.argv[1])
dlls = [n.split("/")[-1] for n in z.namelist() if n.lower().endswith(".dll")]
plain = [
    d
    for d in dlls
    if not d.lower().startswith(("lima-", "liblimabinding"))
    and not re.search(r"-[0-9a-f]{32}\.dll$", d)
]
print(len(dlls), "DLLs; non-LIMA without hash suffix:", plain or "none")
