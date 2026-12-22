# Release notes

This page summarizes the main changes of each major release of LIMA and what
to change when upgrading. The full list of changes of each release, generated
from its pull requests, is on its
[GitHub release](https://github.com/aymara/lima/releases).

## LIMA 4.3.0

LIMA 4.3.0 comes with aymara 0.15.0 and the v0.7.0 models. It improves the
neural named entity recognition (`ner-deep`, `ner-fusion`) of German,
English, Spanish, French, Italian, Dutch, Polish, Portuguese and Russian.

**Constrained decoding.** The entity tags are now decoded with the
constraints of the IOB2 scheme: an entity can no longer start with an `I-`
tag or change type in the middle. On gold corpora (UNER, CoNLL-2002 and
2003), this gains 2.9 F1 on average with the same models (69.8 to 72.7),
with no loss of speed. The entities found change: upgrading changes the
`ner-deep` output.

**v0.7.0 models.** `lima_models` installs the v0.7.0 release: the named entity
models of the 9 languages and their optional `ner-nc-<lang>` packages are
retrained, the model kept being the one with the best entity F1 on the
development data. The default models score as before (72.9 on average on
the gold corpora), the `ner-nc-<lang>` packages gain 0.5 (74.7). The other
models are those of v0.6.0. The v0.7.0 models load in earlier versions of
LIMA, without the constrained decoding.

**Training.** `deeplima-train-tag` has two new options for the entity
models, `--crf` (a CRF layer) and `--shape-dim` (a word shape feature); they
did not improve the scores on the gold corpora and are not used by the
released models. A model trained with `--shape-dim` does not load in
earlier versions of LIMA, which now refuse a model whose inputs they do not
know.

## LIMA 4.2.1

LIMA 4.2.1 comes with aymara 0.14.1 and the v0.6.0 models. `lima_models`
installs the v0.6.0 release: the same models as v0.5.1, plus the optional
named entity packages `ner-nc-<lang>` of German, English, Spanish, French,
Italian, Dutch, Polish, Portuguese and Russian (`lima_models -i ner-nc-fra`).
Trained on WikiNER and WikiNEuRal, they gain 2.5 F1 on average over the
default models on gold corpora, and are licensed CC BY-NC-SA 4.0, for
non-commercial research only (see
[Named entity recognition](../guides/ner.md#neural-ner)).

**Fix.** Reading a file that is not a LIMA binary file (e.g. text given as
compiled rules) could put random bytes in the error message; it now fails
with "truncated string field".

## LIMA 4.2.0

LIMA 4.2.0 comes with the Python package aymara 0.14.0 and the v0.5.1 models.
It changes what `ner-fusion` does, fixes the CoNLL-U output of the pipelines
with ModEx rules, and prepares optional named entity models.

**`ner-fusion`.** In English and French, `ner-fusion` (`ner-fusion-pretok`)
now runs only the ModEx rules of the types the neural model lacks: numbers,
units, dates, amounts, events and products. These rules no longer re-type or
cut a neural entity (the planet "Mars" became a month, "7 World Trade
Center" a number); they can still build a larger entity on one. The persons,
locations, organizations and miscellaneous entities are those of `ner-deep`.
Scored on gold corpora (UNER, CoNLL-2002 and CoNLL-2003), the former
`ner-fusion` lost up to 4 F1 on these types; the rules alone (`deepud`) score
below the neural model on every test set.

**Fixes.**

- A token that a ModEx rule matches without keeping it in the entity (the
  `-` of "two - year - old") was missing from the CoNLL-U output.
- ModEx entities no longer span a sentence boundary. Such entities took
  tokens of the previous sentence and caused "not found in segmentation
  mapping" errors.
- The `# text` line of each sentence is the text of its tokens. It was
  garbled with CoNLL-U input, and could lose the first or last word of a
  sentence, or be empty, with raw text.

**Upgrading.** With CoNLL-U input (`*-pretok` pipelines), the `Pos=` values
of the MISC column now count from 1, as with raw text. In Python, the first
token of a pre-tokenized document has `idx` 0 (was −1).

**Optional NER models.** The NER unit tries `ner-<lang>-nc.pt` before
`ner-<lang>.pt`, and `lima_models` can install optional packages
(`lima_models -i ner-nc-fra`) with their own licence. They will hold better
models trained on WikiNER and WikiNEuRal, under the non-commercial licence of
WikiNEuRal (CC BY-NC-SA 4.0), in a later models release; the default models
stay those trained on WikiNER.

## LIMA 4.1.0

LIMA 4.1.0 comes with the Python package aymara 0.13.0 and the v0.5.1 models.
It adds neural named entity recognition for 9 languages.

**Neural NER.** The `RnnNER` unit recognizes persons, locations,
organizations and miscellaneous entities with deeplima models trained on
WikiNER, for German, English, Spanish, French, Italian, Dutch, Polish,
Portuguese and Russian. Their entity F1 on the WikiNER test splits (gold
tokenization) goes from 84.5 (English) to 90.1 (Dutch), the same through the
LIMA pipelines as with the `deeplima` command. The pipelines:

- `ner-deep` (`ner-deep-pretok` for CoNLL-U input) in the 9 languages;
- `ner-fusion` (`ner-fusion-pretok`) in English and French: the neural
  entities, then the ModEx rules, which add dates, numbers, amounts... and
  may re-type the neural entities (`Location.LOCATION` → `Location.CITY`).

The entities are written like the ModEx ones (`NE=B-Person.PERSON|...` in
the CoNLL-U MISC column, `doc.ents` in Python). See
[Named entity recognition](../guides/ner.md#neural-ner).

**Models.** `lima_models` installs the
[v0.5.1 models](../usage/models.md): those of v0.4.0, Czech, and the NER
model of each of the 9 languages, in its default model (`lima_models -i deu`).
The treebank models of a language (`deu-UD_German-GSD`...) use the same NER
model, installed with the default one.

**Fixes.**

- The dependency parser and the NER unit find their embeddings in the
  resources directories given to the analyzer (`analyzeText
  --resources-dir`, `user_resources_path` in Python), as the tagger does. They
  only looked in `LIMA_RESOURCES` and `~/.local/share/lima/resources`: with
  models installed elsewhere, `deepud` and the NER pipelines could not be
  created.
- The generic UD configuration has the `MiscellaneousMicros` resource, which
  the miscellaneous entities of other media than `ud-eng` and `ud-fra` need.

## LIMA 4.0.1

LIMA 4.0.1 only fixes tests that stopped the Windows and macOS builds of
4.0.0: the 4.0.0 release has no Windows nor macOS packages, use the ones of
[4.0.1](https://github.com/aymara/lima/releases/tag/4.0.1). aymara 0.12.0 is
built on LIMA 4.0.1.

## LIMA 4.0.0

LIMA 4.0.0 comes with the Python package aymara 0.12.0 and the v0.4.0 models.
It is a major release because ModEx rules, some configuration parameters and
the libraries installed by default changed in incompatible ways: see
[Upgrading from LIMA 3](#upgrading-from-lima-3).

### Highlights

**Models.** `lima_models` installs the
[v0.4.0 models](../usage/models.md) by default: 51 languages and 71 models,
trained on Universal Dependencies 2.18. Chinese, Finnish, Korean, Slovenian
and Ukrainian are new, and Japanese, Arabic and Latin are retrained. Their
evaluation is in [Accuracy and speed](../usage/performance.md).

**ModEx rules.**

- [ModEx packages](../guides/writing-a-modex.md#packaging-and-installing-a-modex):
  a ModEx and its resources, in a directory found at run time through
  `LIMA_MODEX` or `$XDG_DATA_HOME/lima/modex`, without changing LIMA's
  configuration; the `lima_modex.py` tool packs, checks, installs, lists and
  removes them.
- [Constraints and actions written in Python](../reference/modex-rules.md#constraints-and-actions-in-python).
- [Regular expression units](../reference/modex-rules.md#regular-expressions)
  (`re"<regex>"`) matching the token forms.
- `use subautomatons <file>` shares sub-automatons between rules files;
  compilation errors give the chain of included files.
- Actions designate the same elements as constraints, the element indexes
  of groups and sub-automatons are those documented, and event templates
  get the elements of the match (see below).
- Numex: real numbers, numbers in groups of digits, multipliers after digits
  and spelled out numbers, and French numbers such as "vingt et un" get
  their values.

**Runtime pipelines.** `LimaAnalyzer` (C++, and the Python bindings) creates
pipelines at run time (`createPipeline`), inserts a unit at a given place
(`insertPipelineUnit`) or removes one (`removePipelineUnit`), and compiles
and loads ModEx rules (`compileRules`, `loadRecognizerRules`). See
[Architecture](../developers/architecture.md#configuration-drives-behavior)
and, from Python, [Using LIMA from Python](../usage/python.md).

**[User dictionaries](../usage/user-dictionaries.md) for the neural
pipelines:** user lemmas and multiword tokens that override the models'.

**Tokenization.** The RnnTokenizer repairs the abbreviations of a
per-language list (English `Mr.`, `Dr.`…) that the model split from their
period or took for a sentence end (see
[RnnTokenizer](../reference/process-units/neural.md#rnntokenizer)).

**Memory.** The fastText embeddings of a language are loaded once per
process, and `analyzeText -l ud-<lang>` no longer loads the models a second
time for the `ud` media: on the English treebank, the peak memory of
`analyzeText -l ud-eng -p deepud` goes from 4.7 GB to 3.1 GB, and its time
from 20 s to 12 s.

**Robustness and diagnostics.**

- A configuration error names the file(s) where the missing module, group
  or parameter was searched for.
- When a pipeline cannot be created, the error says why (e.g. which model
  file is missing and how to install it).
- A failed analyzer construction no longer leaves the other analyzers of
  the language unusable.
- No exception leaves the Qt event loop of the command line tools.

**Training.** `deeplima-train-lemmatization` evaluates on the dev set and
stops early, and `deeplima-train-dp` takes its inputs from the tagger model
(see [Training neural models](../developers/training-models.md)).

**Deployment and documentation.** A `docker-compose.yml` file (see
[Docker](../install/docker.md#docker-compose)), and new pages on the
[configuration and resources search paths](../usage/configuration.md#search-paths),
the [dumpers and handlers](../developers/dumpers-and-handlers.md) and the
[event analysis units](../reference/process-units/events.md).

### Upgrading from LIMA 3

**Models.** The v0.4.0 models need LIMA 4.0.0, and LIMA 4.0.0 is tested with
them. Install them again with `lima_models` (models of the v0.3.0 release
remain usable with `LIMA_MODELS_REVISION=v0.3.0`).

**ModEx rules.** Check your rules, then compile them again with
`compile-rules`:

- **Element indexes of groups and sub-automatons.** A group or a
  sub-automaton is always one element of its context: `X.N.M` is the `M`-th
  element of the group or sub-automaton at position `N`. A sub-automaton
  with other elements in its context needed an additional level
  (`right.2.1.M`, now `right.2.M`), and a group could be flattened in its
  context. LIMA's own rules were updated (`X.N.1.M` → `X.N.M`).
- **Action arguments.** Actions with an element argument
  (`SetEntityFeature(right.1,...)`) designate the same element as a
  constraint with the same index: the single token of a context is
  `right.1`/`left.1` (it was `right`/`left`), the trigger is `trigger.1`, and
  `right.1` no longer also designates `right.10` to `right.19`. Actions that
  had no effect may now apply.
- **Constraints on absent optional elements** now hold, whatever the order
  in which the elements are matched: a rule that failed because of one may
  now match.
- **Event templates.** `=>AddTemplateElement` (an action) applies to the
  elements of the match; a role defined twice in a template, or more
  elements than the cardinality of a role, is now reported as an error.

See the [ModEx rules reference](../reference/modex-rules.md#constraints-and-actions).

**Removed configuration parameters and components.**

- The `testAllVertices` parameter of `ApplyRecognizer` is removed: it did
  not do what was documented. Remove it from your configuration files and
  rules headers.
- The `storedData` (`FeatureStoredData`) feature extractor of the dumpers is
  removed: it returned the token position.
- Reading compiled rules holding a deaccentuated transition, which
  `compile-rules` has not produced for a long time, is now an error.

**Legacy pipelines.** The libraries only used by the deprecated `eng`,
`fre` and `por` pipelines (`lima-lp-flattokenizer`, `lima-lp-analysisdict`,
`lima-lp-morphologicanalysis`, `lima-lp-postagger`) and the
`compile-dictionary`, `desaccent` and `composedDict` tools are only built
with `-DWITH_LEGACY_PIPELINES=ON` (`gbuild.sh -r legacy`). `lima-lp-dictionary`
is deleted. Code linking to these libraries must enable this option (see
[Pipelines](../usage/pipelines.md#legacy-pipelines-deprecated)).

**Other behavior changes.**

- `analyzeText -l ud-<lang>` no longer initializes the `ud` media too: use
  `-l ud` explicitly for its pipelines.
- XML reader: an attribute declared in `attributeNames` sets a document
  property only when it is present (an empty value used to hide the one of
  an element).
- Numex gives normalized values to more numbers (see above), and the
  `NE-value` of an entity is written once in the CoNLL-U `MISC` column.

### Other fixes

- CoNLL-U output: a sentence ending inside an entity ends there.
- The lemmatizer accepts tagger values unknown to its model.
- The organization lists of the `ud` and `ud-eng` named entities rules are
  synced with the English ones.
- The GUI opens files on Windows and files whose path holds a `:`.
- A deadlock of the file system watcher is fixed.

## Earlier releases

The changes of LIMA 3.2.0 and earlier releases are listed on their
[GitHub releases](https://github.com/aymara/lima/releases).
