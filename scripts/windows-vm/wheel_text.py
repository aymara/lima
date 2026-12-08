# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Character offsets of the tokens and entities of an installed aymara wheel."""
import aymara.lima

lima = aymara.lima.Lima(
    "ud-eng", pipes="deepud", meta={"udlang": "eng-UD_English-MERGE"}
)
doc = lima("Emmanuel Macron visited Berlin.")
print("doc.text:", repr(doc.text))
print([(t.text, t.idx, len(t)) for t in doc])
print([(e.start, e.end, e.label) for e in doc.ents])
