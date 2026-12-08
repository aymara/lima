# Neural units

The neural process units are built on the in-tree `deeplima` library. They
run on the CPU with its Eigen-based inference engine; the models, trained with
libtorch, are converted from the libtorch format when they are loaded. They are used by the `deepud`, `deepud-pretok` and `deeplima`
[pipelines](../../usage/pipelines.md) and defined in
[`lima-lp-ud.xml`](https://github.com/aymara/lima/blob/main/lima_linguisticprocessing/conf/lima-lp-ud.xml).

Their model file names are built from a prefix in which `$udlang` is replaced
by the treebank identifier selected at analysis time (e.g.
`eng-UD_English-MERGE`, see [Language models](../../usage/models.md)). Models
are searched in the `ud` subdirectory of the unit's directory in the
resources, e.g. `RnnTokenizer/ud/tokenizer-eng-UD_English-MERGE.pt`.

All these units accept a `data` parameter naming the sentence boundaries data
they use or produce (default: `SentenceBoundaries`).

## RnnTokenizer

**Class:** RnnTokenizer

**Role:** splits the text into tokens and sentences with a neural model. It is
the first unit of the `deepud` and `deeplima` pipelines.

**Inputs:** an AnalysisContent containing the initial text.

| Parameter | Description |
| --- | --- |
| `model_prefix` | Model file name without extension, in `RnnTokenizer/ud/`. Default configuration: `tokenizer-$udlang` |
| `userMwtDictionaries` (list) | Optional. User multiword token files, added to the `*.mwt` files of `RnnTokenizer/ud/user/<language>/`; see [User dictionaries](../../usage/user-dictionaries.md#multiword-tokens) |

**Effects:** creates the `AnalysisGraph` (one vertex per token) and the
sentence boundaries.

**Abbreviations:** when the resources hold a
`RnnTokenizer/ud/abbreviations-<lang>.txt` file (one abbreviation per line,
e.g. `Mr.`), the tokens a model split into a word and a contiguous `.`
spelling one of them are merged back, and a sentence break after such an
abbreviation is removed. The list should only hold abbreviations that never
end a sentence, such as titles (`Mr.`, `Dr.`, `Prof.`), not `etc.` or
`U.S.`. LIMA ships the English one; without a list for the language, the
model's output is kept as is.

## ConlluReader

**Class:** ConlluReader

**Role:** reads already tokenized text in CoNLL-U format instead of tokenizing
raw text. It is the first unit of the `deepud-pretok` pipeline.

| Parameter | Description |
| --- | --- |
| `boundaryMicro` | Category used for sentence boundaries (`SENT` in the default configuration) |

**Effects:** creates the `AnalysisGraph` and the sentence boundaries from the
CoNLL-U tokens and sentences.

## RnnTokensAnalyzer

**Class:** RnnTokensAnalyzer

**Role:** assigns to each token its universal part of speech and
morphological features and, when a lemmatizer model is available, its lemma.

**Preconditions:** the `AnalysisGraph` and the sentence boundaries exist.

| Parameter | Description |
| --- | --- |
| `tagger_model_prefix` | Tagger model name in `RnnTagger/ud/`. Default configuration: `tagger-$udlang` |
| `lemmatizer_model_prefix` | Lemmatizer model name in `RnnLemmatizer/ud/`. Default configuration: `lemmatizer-$udlang`. An optional `.dic` file with the same name is used as a lemma cache |
| `userLemmaDictionaries` (list) | Optional. User lemma files, added to the `*.dic` files of `RnnLemmatizer/ud/user/<language>/`; see [User dictionaries](../../usage/user-dictionaries.md#lemmas) |

**Effects:** creates the `PosGraph` and the annotation data; makes the
tagging results available to the dependency parser.

If no lemmatizer model is installed for the treebank, the lemmas are left
empty.

## RnnDependencyParser

**Class:** RnnDependencyParser

**Role:** computes the labeled dependency tree of each sentence (heads and
relations), using the features predicted by the tagger.

**Preconditions:** `RnnTokensAnalyzer` has been run.

| Parameter | Description |
| --- | --- |
| `dependency_parser_model_prefix` | Parser model name in `RnnDependencyParser/ud/`. Default configuration: `dependencyParser-$udlang` |
| `tagger_model_prefix` | Name of the tagger model whose outputs feed the parser. Default configuration: `tagger-$udlang` |

**Effects:** creates the `SyntacticData` holding the dependency relations,
written in the HEAD and DEPREL columns by `conllDumper`.

If no parser model is installed for the treebank, the unit does nothing.

## RnnNER

**Class:** RnnNER

**Role:** neural named entity recognition. Tags the tokens with IOB entity
tags (`B-PER`, `I-LOC`...) and creates a specific entity for each span, as the
ModEx rules do. Tokens already in an entity (e.g. found by ModEx rules run
before) are left alone.

| Parameter | Description |
| --- | --- |
| `model_prefix` | Model name, in `RnnNER/<media>/`. `$lang` is replaced by the language code of the `udlang` metadata (`eng` for `eng-UD_English-MERGE`), `$udlang` by the whole value. Default configuration: `ner-$lang` |
| `graph` | Graph to work on. Default: `PosGraph` |
| `data` | Sentence boundaries. Default: `SentenceBoundaries` |

An optional `<model>.cfg` file next to the model maps its entity types to LIMA
ones, one `TYPE:Group.TYPE` line each. By default `PER`, `LOC`, `ORG` and
`MISC` are `Person.PERSON`, `Location.LOCATION`,
`Organization.ORGANIZATION` and `Miscellaneous.MISCELLANEOUS`.

Used by the `ner-deep` and `ner-fusion` pipelines of `ud-eng` and `ud-fra`, and by
the `ner-deep` pipelines of `ud-deu`, `ud-spa`, `ud-ita`, `ud-nld`, `ud-pol`,
`ud-por` and `ud-rus`.
No models are published yet: see
[Named entity recognition](../../guides/ner.md#neural-ner).
