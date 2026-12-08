# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

"""Smoke test of an installed aymara wheel."""
import time

t = time.time()
import aymara.lima  # noqa: E402

lima = aymara.lima.Lima("ud-eng", pipes="deepud",
                        meta={"udlang": "eng-UD_English-MERGE"})
print(f"init: {time.time() - t:.1f} s")
doc = lima("The French president Emmanuel Macron visited Berlin on March 3rd, 2025.")
for token in doc:
    print(token.i, token.text, token.lemma, token.pos, token.head, token.dep,
          token.ent_type)
print("entities:", [(e.text, e.label) for e in doc.ents])
