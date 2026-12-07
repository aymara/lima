# Command line

`analyzeText` is the main command-line analyzer. It analyzes one or more text
files with a given language and pipeline.

```bash
analyzeText -l eng-UD_English-MERGE -p deepud file1.txt file2.txt
```

By default, the result is written on standard output in
[CoNLL-U](output-formats.md). Input files must be UTF-8 encoded.

The language (`-l`) selects the language configuration and, for neural
pipelines, the models: see [Language models](models.md). The pipeline (`-p`)
selects the sequence of processing steps: see [Pipelines](pipelines.md).

## Options

| Option | Meaning |
| --- | --- |
| `-l`, `--language <lang>` | Language to initialize and use. Can be repeated |
| `-p`, `--pipeline <name>` | Analysis pipeline to use |
| `--meta <k1:v1,k2:v2>` | Metadata passed to the analysis, e.g. `udlang:eng-UD_English-MERGE` |
| `-d`, `--dumper <name>` | Output handler to use: the `handler` parameter of a dumper of the pipeline (e.g. `simpleStreamHandler`), or one of the aliases `text` (the default, `simpleStreamHandler`), `bow` (`bowTextWriter`), `bowh` (`bowTextHandler`), `fullxml` (`fullXmlSimpleStreamHandler`), `ltr` (`ltrTextHandler`), `event` (`eventHandler`). Its class is the one of the group of this name in the `Resources` module of the configuration. The matching dumper must be in the pipeline (a warning tells otherwise). See [Dumpers and handlers](../developers/dumpers-and-handlers.md) |
| `-o`, `--output <dumper>:<dest>` | Where a dumper writes: `stdout` or a suffix appended to the input file name |
| `-s`, `--split-mode <mode>` | `none` (default), `lines` or `para`: analyze each line or paragraph independently |
| `--inactive-units <unit>` | Deactivate a process unit of the pipeline. Can be repeated |
| `--availableUnits` | List the known process units and exit |
| `--config-dir <dirs>` | Directories containing the configuration files, separated by `:` (`;` on Windows). Replaces the `LIMA_CONF` list (see [search paths](configuration.md#command-line-options)) |
| `--resources-dir <dirs>` | Directories containing the linguistic resources, separated by `:` (`;` on Windows). Replaces the `LIMA_RESOURCES` list (see [search paths](configuration.md#command-line-options)) |
| `--common-config-file <file>` | Common configuration file (default `lima-common.xml`) |
| `--lp-config-file <file>` | Linguistic processing configuration file (default `lima-analysis.xml`) |
| `-c`, `--client <id>` | Linguistic processing client (default `lima-coreclient`) |
| `-v`, `--version` | Print the LIMA version |
| `-h`, `--help` | Print the help |

## Examples

Analyze raw text with the full neural pipeline:

```bash
analyzeText -l fra-UD_French-MERGE -p deepud article.txt
```

Analyze an already tokenized CoNLL-U file:

```bash
analyzeText -l fra-UD_French-MERGE -p deepud-pretok corpus.conllu
```

Analyze French text, named entities included (the `ud-fra` media runs the
[ModEx](../guides/ner.md) rules after the neural analysis):

```bash
analyzeText -l ud-fra -p deepud --meta udlang:fra-UD_French-MERGE article.txt
```

Analyze a file line by line (one sentence or document per line):

```bash
analyzeText -l eng-UD_English-MERGE -p deepud -s lines sentences.txt
```

## Other commands

| Command | Role |
| --- | --- |
| `lima` | The [graphical interface](gui.md) (C++ installation) or a simple file analyzer (Python package) |
| `limaserver` | An HTTP server exposing the analyzer (see [Docker](../install/docker.md#running-the-lima-server)) |
| `lima_models.py` | Install [language models](models.md) |
| `compile-rules` | Compile [ModEx rules](../guides/writing-a-modex.md) |
| `readBowFile` | Print the content of a binary bag-of-words file (see [Output formats](output-formats.md#bag-of-words)) |
| `deeplima` | The standalone neural analyzer of the deeplima library (see [Training neural models](../developers/training-models.md)) |
