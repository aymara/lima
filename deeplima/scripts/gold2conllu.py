#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT
"""Convert a gold NER test set to the CoNLL-U files of wikiner2conllu.py.

The output has the IOB2 entity tag in the UPOS column, one token per line and
nothing else, as the WikiNER test files: a LIMA ``*-pretok`` pipeline analyzes
it and eval_ner_conllu.py scores the result against it.

Input formats:

- ``uner``: a Universal NER file (https://www.universalner.org/), ``.iob2``
  with ``id form tag ...`` lines. UNER tags the syntactic words of a UD
  treebank, while LIMA's NER models are trained on surface tokens (WikiNER
  writes ``do``, not ``de o``). With ``--ud``, the UD file of the same
  treebank, the words of each multiword token are merged back into its
  surface form, with the tag of its first word, or of its first non-O word
  if the first one is O (a B- tag is kept). The UD file must be the version
  named in the README of the UNER treebank. UNER has its own sentence ids
  and order: the sentences of both files are matched by their words.
  Without ``--ud``, the words are kept: right for English, whose WikiNER
  tokens split the clitics as UD does (``do n't``, ``Obama 's``).
- ``conll``: the CoNLL-2002/2003 column format (form first, IOB2 tag last,
  ``-DOCSTART-`` lines dropped). The CoNLL-2003 file of the Hugging Face
  dataset ``eriktks/conll2003`` is a Parquet file: ``parquet`` reads it
  (needs pyarrow), with its integer tags mapped to their names.
"""

import argparse
import json
import sys
from pathlib import Path


def read_uner(path):
    """Yield (sent_id, [(word id, form, tag)]) from a UNER .iob2 file."""
    sent_id, words = None, []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("# sent_id = "):
                sent_id = line[len("# sent_id = ") :]
            elif line.startswith("#"):
                continue
            elif not line:
                if words:
                    yield sent_id, words
                sent_id, words = None, []
            else:
                cols = line.split("\t")
                words.append((int(cols[0]), cols[1], cols[2]))
    if words:
        yield sent_id, words


def read_ud(path):
    """Yield ([word forms], {first word id: (last word id, surface form)}) for
    each sentence of a UD file."""
    words, mwts = [], {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                if words:
                    yield words, mwts
                words, mwts = [], {}
            elif line[0].isdigit():
                cols = line.split("\t")
                if "-" in cols[0]:
                    first, last = cols[0].split("-")
                    mwts[int(first)] = (int(last), cols[1])
                elif "." not in cols[0]:
                    words.append(cols[1])
    if words:
        yield words, mwts


def merge_tags(tags):
    """The tag of a multiword token from the tags of its words."""
    for tag in tags:
        if tag != "O":
            return tag
    return "O"


def uner_sentences(path, ud_path, stats):
    ud = {}
    if ud_path:
        for words, mwts in read_ud(ud_path):
            ud.setdefault(tuple(words), mwts)
    for sent_id, words in read_uner(path):
        ranges = {}
        if ud_path:
            key = tuple(form for _, form, _ in words)
            if key not in ud:
                sys.exit(f"{path}: no sentence of {ud_path} has the words of {sent_id}")
            ranges = ud[key]
        by_id = {wid: (form, tag) for wid, form, tag in words}
        tokens, skip_to = [], 0
        for wid, form, tag in words:
            if wid <= skip_to:
                continue
            if wid in ranges:
                last, surface = ranges[wid]
                tags = [by_id[i][1] for i in range(wid, last + 1)]
                if len(set(tags)) > 1:
                    stats["mixed"] += 1
                tokens.append((surface, merge_tags(tags)))
                stats["mwt"] += 1
                skip_to = last
            else:
                tokens.append((form, tag))
        yield tokens


def conll_sentences(path):
    tokens = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            cols = line.split()
            if not cols or cols[0] == "-DOCSTART-":
                if tokens:
                    yield tokens
                tokens = []
                continue
            tokens.append((cols[0], cols[-1]))
    if tokens:
        yield tokens


def parquet_sentences(path):
    import pyarrow.parquet as pq

    table = pq.read_table(path)
    features = json.loads(table.schema.metadata[b"huggingface"])["info"]["features"]
    names = features["ner_tags"]["feature"]["names"]
    for row in table.to_pylist():
        if row["tokens"] and row["tokens"][0] != "-DOCSTART-":
            yield [(t, names[n]) for t, n in zip(row["tokens"], row["ner_tags"])]


def write_conllu(sentences, path, prefix):
    n_sentences = n_tokens = 0
    with open(path, "w", encoding="utf-8") as out:
        for n, sentence in enumerate(sentences, 1):
            out.write(f"# sent_id = {prefix}-{n}\n")
            out.write(f"# text = {' '.join(form for form, _ in sentence)}\n")
            for i, (form, tag) in enumerate(sentence, 1):
                out.write(f"{i}\t{form}\t_\t{tag}\t_\t_\t_\t_\t_\t_\n")
            out.write("\n")
            n_sentences += 1
            n_tokens += len(sentence)
    return n_sentences, n_tokens


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("format", choices=["uner", "conll", "parquet"])
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--ud", type=Path, help="uner: the UD file, to restore multiword tokens"
    )
    parser.add_argument(
        "--prefix", default=None, help="sent_id prefix (default: output stem)"
    )
    args = parser.parse_args()

    stats = {"mwt": 0, "mixed": 0}
    if args.format == "uner":
        sentences = uner_sentences(args.input, args.ud, stats)
    elif args.format == "conll":
        sentences = conll_sentences(args.input)
    else:
        sentences = parquet_sentences(args.input)
    n_sentences, n_tokens = write_conllu(
        sentences, args.output, args.prefix or args.output.stem
    )
    print(f"{args.output}: {n_sentences} sentences, {n_tokens} tokens", end="")
    if args.format == "uner" and args.ud:
        print(
            f", {stats['mwt']} multiword tokens"
            f" ({stats['mixed']} with words of different tags)",
            end="",
        )
    print()


if __name__ == "__main__":
    main()
