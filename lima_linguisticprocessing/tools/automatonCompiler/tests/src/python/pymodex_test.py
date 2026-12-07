# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT
"""Python functions of the ModEx tests (PythonModexTest, python.rules)."""

import datetime


def is_short(token):
    return len(token.text) <= 5


def ordered(first, second):
    return first.position < second.position


def describe(token):
    return (token.text, token.lemma, token.pos, token.position, token.length) == (
        "chien",
        "chien",
        "NOUN",
        7,
        5,
    )


def normalize(match):
    match.features["value"] = match.text.upper()
    match.features["count"] = len(match.tokens)
    match.features["ratio"] = 0.5
    match.features["day"] = datetime.date(2026, 12, 7)
    del match.features["old"]


def from_stored(match):
    match.features["animal"] = match.stored_features["animal"]


def write_stored(match):
    match.stored_features["animal"] = "cat"


def keep(match):
    pass


def reject(match):
    return False


def fails(token):
    raise RuntimeError("boom")
