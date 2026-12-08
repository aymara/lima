#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT
"""Convert a WikiNER file to CoNLL-U train/dev/test sets for deeplima NER.

WikiNER (https://doi.org/10.6084/m9.figshare.5462500) has one sentence per
line, tokens written ``form|pos|ne`` with IOB1 entity tags, and documents
separated by empty lines. This script writes CoNLL-U files where the entity
tag, converted to IOB2 (``B-PER``, ``I-PER``, ``O``...), is in the UPOS
column: ``train-tag --tasks upos`` then trains an entity tagger that the LIMA
``RnnNER`` unit uses.

The sentences are shuffled with a fixed seed and split 70/15/15 (the ratios
used by stanza for WikiNER).

The de, es and nl files are ISO-8859-1, the others UTF-8: the encoding is
chosen from the language code of the file name (--encoding to force one).
Same conversion as ner/wikiner.py in deeplima-training-scripts: keep both in
step.
"""

import argparse
import bz2
import random
import re
import sys
from pathlib import Path

# No UTF-8 line in these, and no byte in 0x80-0x9F: ISO-8859-1, not cp1252
LATIN1_LANGS = {"de", "es", "nl"}


def wikiner_encoding(path):
    """The encoding of a WikiNER file, from its language (aij-wikiner-xx-...)."""
    m = re.search(r"wikiner-([a-z]{2})-", Path(path).name)
    return "latin-1" if m and m.group(1) in LATIN1_LANGS else "utf-8"


def read_wikiner(path, encoding=None):
    """Yield sentences as lists of (form, tag) with IOB1 tags."""
    opener = bz2.open if str(path).endswith(".bz2") else open
    with opener(path, "rt", encoding=encoding or wikiner_encoding(path)) as f:
        for line_no, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            sentence = []
            for item in line.split(" "):
                # The form may contain '|': split from the right.
                parts = item.rsplit("|", 2)
                if len(parts) != 3:
                    sys.exit(f"{path}:{line_no}: malformed token {item!r}")
                sentence.append((parts[0], parts[2]))
            yield sentence


def iob1_to_iob2(tags):
    """Turn IOB1 tags into IOB2: an entity always starts with B-."""
    result = []
    previous = "O"
    for tag in tags:
        if tag.startswith("I-") and (previous == "O" or previous[2:] != tag[2:]):
            tag = "B-" + tag[2:]
        result.append(tag)
        previous = tag
    return result


def write_conllu(sentences, path, prefix):
    with open(path, "w", encoding="utf-8") as out:
        for n, sentence in enumerate(sentences, 1):
            forms = [form for form, _ in sentence]
            tags = iob1_to_iob2([tag for _, tag in sentence])
            out.write(f"# sent_id = {prefix}-{n}\n")
            out.write(f"# text = {' '.join(forms)}\n")
            for i, (form, tag) in enumerate(zip(forms, tags), 1):
                out.write(f"{i}\t{form}\t_\t{tag}\t_\t_\t_\t_\t_\t_\n")
            out.write("\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("wikiner", type=Path, help="aij-wikiner-xx-wp2[.bz2]")
    parser.add_argument("output_dir", type=Path)
    parser.add_argument(
        "--prefix", default=None, help="output file prefix (default: input stem)"
    )
    parser.add_argument(
        "--encoding",
        default=None,
        help="of the WikiNER file (default: latin-1 for de, es and nl, else utf-8)",
    )
    parser.add_argument("--seed", type=int, default=1234)
    parser.add_argument("--train-fraction", type=float, default=0.7)
    parser.add_argument("--dev-fraction", type=float, default=0.15)
    parser.add_argument(
        "--max-sentences",
        type=int,
        default=0,
        help="keep only this many sentences after shuffling (for smoke tests)",
    )
    args = parser.parse_args()

    prefix = args.prefix or args.wikiner.name.removesuffix(".bz2")
    sentences = list(read_wikiner(args.wikiner, args.encoding))
    random.Random(args.seed).shuffle(sentences)
    if args.max_sentences:
        sentences = sentences[: args.max_sentences]

    n_train = int(len(sentences) * args.train_fraction)
    n_dev = int(len(sentences) * args.dev_fraction)
    splits = {
        "train": sentences[:n_train],
        "dev": sentences[n_train : n_train + n_dev],
        "test": sentences[n_train + n_dev :],
    }
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for name, part in splits.items():
        path = args.output_dir / f"{prefix}-{name}.conllu"
        write_conllu(part, path, f"{prefix}-{name}")
        tokens = sum(len(s) for s in part)
        print(f"{path}: {len(part)} sentences, {tokens} tokens")


if __name__ == "__main__":
    main()
