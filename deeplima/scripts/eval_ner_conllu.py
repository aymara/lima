#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT
"""Score LIMA named entities against a gold CoNLL-U file (span P/R/F1).

The gold file has IOB2 tags in its UPOS column (as written by
wikiner2conllu.py). The system file is a LIMA CoNLL-U output, with the entities
in the MISC column (NE=B-Person.PERSON...), computed on the same tokens (e.g.
with a *-pretok pipeline). LIMA entity groups are mapped to the CoNLL types
(Person: PER, Location: LOC, Organization: ORG, Miscellaneous: MISC); the
other groups (dates, numbers...) are ignored. An entity is correct when its
type and its token span are the same in both files, as with conlleval.

With --types, only the entities of these types count, in both files: the
gold corpora that have no MISC (Universal NER) are scored on PER, LOC and ORG,
without counting the MISC entities of the system as errors.

When the system output misses a few tokens (some LIMA pipelines drop a
token that a ModEx entity skips), its tokens are aligned to the gold ones by
their forms, and each missing token counts as O: a warning gives their
number.
"""

import argparse
import difflib
import sys
from collections import Counter

GROUPS = {
    "Person": "PER",
    "Location": "LOC",
    "Organization": "ORG",
    "Miscellaneous": "MISC",
}


def read_sentences(path, tag_of):
    """Yield the (form, tag) list of each sentence, skipping multiword tokens."""
    tags = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                if tags:
                    yield tags
                    tags = []
                continue
            if line.startswith("#"):
                continue
            cols = line.split("\t")
            if "-" in cols[0] or "." in cols[0]:
                continue
            tags.append((cols[1], tag_of(cols)))
    if tags:
        yield tags


def gold_tag(cols):
    return cols[3]


def system_tag(cols):
    for item in cols[9].split("|"):
        if item.startswith("NE="):
            prefix, _, entity = item[3:].partition("-")
            group = entity.split(".")[0]
            if group in GROUPS and prefix in ("B", "I"):
                return f"{prefix}-{GROUPS[group]}"
    return "O"


def spans(tags):
    """IOB tags to a set of (begin, end, type); I- without B- starts a span."""
    result = set()
    begin, kind = None, None
    for i, tag in enumerate(tags + ["O"]):
        prefix, _, t = tag.partition("-")
        if begin is not None and (prefix != "I" or t != kind):
            result.add((begin, i, kind))
            begin = None
        if prefix == "B" or (prefix == "I" and begin is None):
            begin, kind = i, t
    return result


def resplit(system, gold):
    """The system tags cut along the gold sentences: the analyzer may move
    tokens across sentence boundaries, but must keep the token sequence."""
    flat = [token for sentence in system for token in sentence]
    gold_flat = [token for sentence in gold for token in sentence]
    if len(flat) != len(gold_flat):
        flat = align(flat, gold_flat)
    flat = [tag for _, tag in flat]
    result, i = [], 0
    for g in gold:
        result.append(flat[i : i + len(g)])
        i += len(g)
    return result


def align(system, gold):
    """The system tokens on the gold ones, by their forms: a gold token that
    the system misses gets O. Only missing tokens are accepted."""
    matcher = difflib.SequenceMatcher(
        None, [f for f, _ in gold], [f for f, _ in system], autojunk=False
    )
    result = []
    missing = 0
    for op, g1, g2, s1, s2 in matcher.get_opcodes():
        if op == "equal":
            result.extend(system[s1:s2])
        elif op == "delete":
            result.extend((form, "O") for form, _ in gold[g1:g2])
            missing += g2 - g1
        else:
            raise ValueError(
                f"{len(gold)} gold tokens but {len(system)} system ones, "
                f"which differ near gold token {g1 + 1}: {gold[g1][0]!r}"
            )
    print(
        f"warning: {missing} gold tokens missing in the system output",
        file=sys.stderr,
    )
    return result


def prf(correct, found, expected):
    p = correct / found if found else 0.0
    r = correct / expected if expected else 0.0
    f = 2 * p * r / (p + r) if p + r else 0.0
    return 100 * p, 100 * r, 100 * f


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("gold")
    parser.add_argument("system")
    parser.add_argument(
        "--types",
        default=None,
        help="comma-separated entity types to score (default: all)",
    )
    args = parser.parse_args()
    types = set(args.types.split(",")) if args.types else None

    gold = list(read_sentences(args.gold, gold_tag))
    try:
        system = resplit(list(read_sentences(args.system, system_tag)), gold)
    except ValueError as e:
        sys.exit(str(e))

    correct, found, expected = Counter(), Counter(), Counter()
    tokens = 0
    gold = [[tag for _, tag in sentence] for sentence in gold]
    for n, (g, s) in enumerate(zip(gold, system), 1):
        if len(g) != len(s):
            sys.exit(f"sentence {n}: {len(g)} gold tokens but {len(s)} system ones")
        tokens += len(g)
        gs, ss = spans(g), spans(s)
        if types:
            gs = {span for span in gs if span[2] in types}
            ss = {span for span in ss if span[2] in types}
        for _, _, t in gs:
            expected[t] += 1
        for _, _, t in ss:
            found[t] += 1
        for _, _, t in gs & ss:
            correct[t] += 1

    total = prf(sum(correct.values()), sum(found.values()), sum(expected.values()))
    print(
        f"processed {tokens} tokens with {sum(expected.values())} phrases; "
        f"found: {sum(found.values())} phrases; correct: {sum(correct.values())}."
    )
    print("precision: %6.2f%%; recall: %6.2f%%; FB1: %6.2f" % total)
    for t in sorted(set(expected) | set(found)):
        p, r, f = prf(correct[t], found[t], expected[t])
        print(
            f"{t:>12}: precision: {p:6.2f}%; recall: {r:6.2f}%; "
            f"FB1: {f:6.2f}  {found[t]}"
        )


if __name__ == "__main__":
    main()
