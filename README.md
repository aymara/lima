# LIMA - Libre Multilingual Analyzer

![LIMA logo](https://raw.githubusercontent.com/aymara/lima/main/pics/lima-logo.png)

[![Build](https://github.com/aymara/lima/actions/workflows/build.yml/badge.svg)](https://github.com/aymara/lima/actions/workflows/build.yml)
[![Documentation](https://github.com/aymara/lima/actions/workflows/docs.yml/badge.svg)](https://aymara.github.io/lima/)
[![LIMA Python Downloads](https://static.pepy.tech/personalized-badge/aymara?period=total&units=international_system&left_color=black&right_color=brightgreen&left_text=LIMA%20Python%20Downloads)](https://pepy.tech/project/aymara)

LIMA is a multilingual natural language processing analyzer developed by
[CEA LIST](https://list.cea.fr/en/) (LASTI laboratory). It is free software,
available under the MIT license.

- **Neural modules** (trained with libtorch, run on the CPU with Eigen) for tokenization, part-of-speech tagging and
  morphological features, lemmatization and dependency parsing, with
  [models for more than 60 languages](https://huggingface.co/aymaralima/deeplima).
- **ModEx**, a powerful rule-based mechanism to extract entities, relations
  and events in domains where no annotated data exists.

## Why LIMA?

- **Accuracy versus speed**: on the UD 2.18 test sets, with the v0.4.0 models,
  8 CPU threads and no GPU, LIMA analyzes about 7,000 words per second from
  raw text to labeled dependencies. It is 6.6× faster than Stanza (which is
  3.2 LAS points more accurate), 12.5× faster and 2.4 LAS points more
  accurate than Trankit, and 1.5× faster and 18 LAS points more accurate than
  spaCy (speeds are indicative: not all measured on the same machines).
  [Details](https://aymara.github.io/lima/usage/performance/).
- **Many languages, one pipeline**, with a uniform CoNLL-U output.
- **Rules where there is no annotated data**, with ModEx, on top of the neural
  analysis.
- **Embeddable**: C++ library, command line, HTTP server and Python package;
  pipelines configured without changing code; MIT license.

It is slightly less accurate than the most accurate toolkits, such as
Stanza, mainly on dependency parsing, has no GPU support, and its built-in
named entity recognition is limited to English and French.
See [Why LIMA?](https://aymara.github.io/lima/why-lima/) for when to choose
it, or another tool.

## Documentation

**<https://aymara.github.io/lima/>**: installation, user guide, guides,
reference and developer documentation.

## Quick start

With the Python package (Linux x86_64, Windows x64 or macOS on Apple Silicon,
Python ≥ 3.9 on Linux, ≥ 3.10 elsewhere):

```bash
pip install --upgrade pip
pip install aymara==0.11.0
lima_models -i eng
```

```python
import aymara.lima
nlp = aymara.lima.Lima("ud-eng")
doc = nlp("Hello, World!")
print(repr(doc))
```

Other options (Docker image, building from source) are described in the
[installation guide](https://aymara.github.io/lima/install/).

## Contributing

Bug reports and contributions are welcome: see the
[contributing guide](https://aymara.github.io/lima/developers/contributing/).
The documentation sources are in [`docs/`](docs/).
