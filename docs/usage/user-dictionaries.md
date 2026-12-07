# User dictionaries

The neural (`deepud`) pipelines can be corrected or extended for a domain
without retraining a model, with files read when the analyzer starts:

- [lemma overrides](#lemmas): the lemma of chosen words;
- [multiword tokens](#multiword-tokens): contractions to split into
  syntactic words (French *du* → *de le*);
- [domain names](#domain-names-for-named-entities): words or terms recognized
  as named entities by the ModEx rules.

The first two are plain text files (UTF-8, tab-separated), found in the
resources directories (see [Configuring LIMA](configuration.md#resources)) or
listed in the configuration. A new or changed file is used by the analyzers
created after the change.

## Lemmas

The lemma of a word is first looked up in the user lemma dictionaries, before
the lemmatizer's own dictionary, rules and model. Each line gives a word form,
what it must be, and its lemma:

```text
# form    UPOS [FEATS]           lemma
mails	NOUN	mail
tweets	NOUN Number=Plur	tweet
covid	_	COVID-19
```

| Second column | The entry applies to the form when it is tagged with… |
| --- | --- |
| `UPOS FEATS` (a space between them) | exactly this part of speech and these features (the format of the lemmatizer's `.dic` file) |
| `UPOS` | this part of speech, whatever its features |
| `_` | any part of speech |

For each word, the most specific entry wins: the exact part of speech and
features, then the part of speech, then the form alone. The form is matched
exactly, case included: write `Covid` too if it can start a sentence. Empty
lines and lines starting with `#` are ignored. A line that cannot be read, or
whose part of speech or features the lemmatization model does not know, is
skipped with a warning on the error output.

The files are:

1. every `*.dic` file of the `RnnLemmatizer/ud/user/<language>/` directory of
   the resources directories, where `<language>` is the language code of the
   model (`fra` for `fra-UD_French-GSD`), for example
   `~/.local/share/lima/resources/RnnLemmatizer/ud/user/fra/domain.dic`;
2. the files of the `userLemmaDictionaries` list of the `RnnTokensAnalyzer`
   unit in the configuration (an absolute path, or a path relative to a
   resources directory):

    ```xml
    <group name="RnnTokensAnalyzer" class="RnnTokensAnalyzer">
      ...
      <list name="userLemmaDictionaries">
        <item value="/path/to/domain.dic"/>
      </list>
    </group>
    ```

    A file of this list that is not found is an error.

When several files have an entry for the same form and tags, the last one
read wins. Files are read in this order: the files of the resources
directories, by name, the first resources directory (your data home) being
read last; then the files of the configuration list, in order.

User lemmas need the lemmatizer model: they are ignored by a model installed
without it.

## Multiword tokens

A multiword token is a surface token made of several syntactic words: French
*du* is *de* + *le*, English *Apple's* is *Apple* + *'s*. The tokenizer splits
the ones of its model's dictionary (`tokenizer-<model>.pt.mwt`); a user file
adds new ones or replaces the model's ones. It has the format of the model's
file: the surface, a count (not used, write 1), then the words:

```text
# surface  count  word1  word2 ...
dunno	1	do	n't	know
dudit	1	de	ledit
```

Unlike the model's entries, a user entry is always applied: the tokenizer
does not need to predict that the token is a multiword token. A line with
fewer than two words is ignored. The surface must be a token of the
tokenizer: a user entry cannot join tokens it separates.

The files are:

1. every `*.mwt` file of the `RnnTokenizer/ud/user/<language>/` directory of
   the resources directories (e.g.
   `~/.local/share/lima/resources/RnnTokenizer/ud/user/fra/domain.mwt`);
2. the files of the `userMwtDictionaries` list of the `RnnTokenizer` unit in
   the configuration, as for the lemmas.

They are read in the same order as the lemma files, a later entry replacing
an earlier one for the same surface.

## Domain names for named entities

The `ud-eng` and `ud-fra` media recognize named entities with
[ModEx rules](../reference/modex-rules.md), which read word lists (`.lst`
files) when they are compiled. The lists of LIMA cannot be extended without
rebuilding its linguistic resources, but your own names can be recognized by
a small ModEx of your own, installed as a
[ModEx package](../guides/writing-a-modex.md#packaging-and-installing-a-modex):
no rebuilding of LIMA nor of its resources is needed.

A list of names is a word class, one name per line:

```text
@DomainOrg=(
Acme,
Initech,
Globex
)
```

and a rule makes an entity of each word of the class, here of the
`Organization.ORGANIZATION` type of LIMA; a name made of several tokens needs
its own rule, its other tokens being given in the right context:

```text
set encoding=utf8
using modex Organization-modex.xml
using groups Organization
set defaultAction=>CreateSpecificEntity()
use domain-orgs.lst

@DomainOrg:::ORGANIZATION:
Umbrella::Corporation:ORGANIZATION:
```

Compile the rules for each media with `compile-rules`, then declare in the
package a recognizer resource for the compiled file, a process unit applying
it and a pipeline adding this unit to `deepud`: the
[Writing a ModEx](../guides/writing-a-modex.md) guide describes each step,
and the [Python API](python.md) can do the same at run time
(`compileRules`, `addResource`, `addProcessUnit`, `addPipeline`).
