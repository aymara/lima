# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""LIMA (aymara wheel) and PyTorch in the same process, in a given import order."""
import sys

order = sys.argv[1]
if order == "torch-first":
    import torch
    print("torch", torch.__version__, torch.ones(2))
import aymara.lima  # noqa: E402

lima = aymara.lima.Lima(
    "ud-eng", pipes="deepud", meta={"udlang": "eng-UD_English-MERGE"}
)
doc = lima("Emmanuel Macron visited Berlin.")
tokens = []
for t in doc:
    tokens.append((t.text, t.pos))
print("lima:", tokens)
if order == "lima-first":
    import torch
    print("torch", torch.__version__, torch.ones(2))
print("OK", order)
