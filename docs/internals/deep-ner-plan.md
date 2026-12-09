# Neural NER (issue #100): status and plan

Issue [#100](https://github.com/aymara/lima/issues/100) asks for neural NER
models for the other WikiNER languages (de, es, it, nl, pl, pt, ru), English
and French being marked "done".

## Status on 2026-12-07 (before this work)

- **The "done" English and French models no longer exist.** They were the
  TensorFlow models of `TensorflowSpecificEntities`, deleted with TensorFlow
  (c0a00075, see `tf-removal-plan.md`). Their tag set mapped the CoNLL types to
  ModEx types (`B-PER` → `Person.PERSON`, `LOC` → `Location.LOCATION`, `ORG` →
  `Organization.ORGANIZATION`, `MISC` → `Miscellaneous.MISCELLANEOUS`); the
  English model was trained on CoNLL-03, the French one on WikiNER.
- **No libtorch NER model was ever published**: no `ner` asset in any
  `aymara/lima-models` release, no `RnnNER/` resource directory.
- **The `RnnNER` unit (libtorch) was never used**: only in a commented-out
  pipeline, removed in a8fedc70 (2023). Its `process()` could not work:
  - null dereference of `entityFound` on the first `O` → `B-` transition, and
    again in the branch that resets it then uses it;
  - an entity was only created when ModEx had already annotated the same
    single token with the same type;
  - `m_tags` was never cleared (tags of a document shifted onto the next);
  - `token_pos::m_len` was a character count paired with UTF-8 bytes (the
    RnnTokensAnalyzer bug fixed earlier), and the sentence flag AND-ed a LIMA
    status enum with a deeplima bit flag;
  - it replaced the `PosGraph` with an empty one;
  - its model name `ner-$udlang` needed one copy of a language model per UD
    treebank.
- **`ner-deep`, `ner-fusion` (and `-pretok`) were dangling for UD**:
  `lima-analysis.xml` mapped them for the `ud` media, which never defined them
  ("Cannot create the pipeline"). In the legacy `eng`/`fre` media they are
  aliases of the ModEx rules since the TF removal.
- **What works**: the ModEx rules of `deepud` on `ud-eng` and `ud-fra`
  (persons, organizations, locations, dates, numbers...), see `ner.md`.
- `ud-eng` did not load `MiscellaneousMicros` (`ud-fra` does), needed to
  create `Miscellaneous` entities.

## Training path

`deeplima-train-tag --tasks upos` trains a BiLSTM tagger on any tag set put in
the UPOS column, and `RnnNER` reads class 0 of such a model, so no new trainer
is needed:

1. `deeplima/scripts/wikiner2conllu.py aij-wikiner-xx-wp2.bz2 out/ --prefix xx`
   converts WikiNER (IOB1, `form|pos|ne`) to CoNLL-U with IOB2 tags in UPOS,
   shuffled with seed 1234 and split 70/15/15 (stanza's ratios; WikiNER has no
   official split).
2. `deeplima-train-tag -t xx-train.conllu -d xx-dev.conllu -e <embd> -n ner-xxx
   --tasks upos --max-epochs-without-improvement 5`. Use **the embeddings of
   the language's tagger** (`fr-…-w2-…-lr0.02-m1000.ftz`,
   `en-…-d128-…-m100.ftz` for the MERGE models): the fastText model is then
   shared with the tagger and the parser (#287) instead of loaded once more.
   On CPU, an epoch of the 2.45M French training tokens takes about 3 minutes.
3. Install as `RnnNER/ud/ner-<lang>.pt` (`<lang>` = ISO 639-3 code, e.g.
   `ner-fra.pt`), with an optional `ner-<lang>.cfg` (`TYPE:Group.TYPE` lines)
   when the types are not PER/LOC/ORG/MISC.
4. `deeplima/scripts/eval_ner_conllu.py gold-test.conllu lima-output.conllu`
   scores entities (span P/R/F1, conlleval-like) of a `ner-deep-pretok` run
   on the test split.

## Changes of this branch

- `RnnNER` rewritten: lenient IOB decoding, entities created with
  `CreateSpecificEntity` (as the ModEx rules and `SpecificEntitiesLoader`), on
  the `PosGraph` without replacing it, sentence breaks from
  `SentenceBoundaries`, byte lengths, tokens already in an entity left alone
  (for `ner-fusion`), `$lang` in the model name, default type mapping. An
  entity never crosses a sentence end: it broke the sentences of the CoNLL-U
  dumper.
- `ner-deep`, `ner-deep-pretok`, `ner-fusion`, `ner-fusion-pretok` defined for
  `ud-eng` and `ud-fra` and mapped in `lima-analysis.xml` (instead of the
  dangling `ud` entries). `ner-fusion` runs `RnnNER`, then the ModEx rules
  (see the results for the order and what the rules change).
- `ud-eng` loads `Miscellaneous-modex.xml/resources-ud-eng`.

## Results (2026-12-07)

Models trained on CPU (`deeplima-train-tag` defaults, the MERGE taggers'
embeddings), best dev checkpoint after about 20 epochs, training not finished.

Whole test split, tagged by the `deeplima` CLI:

| | F1 | PER | LOC | ORG | MISC |
| --- | --- | --- | --- | --- | --- |
| fra (524k tokens) | 76.4 | 86.9 | 79.8 | 63.8 | 52.9 |
| eng (527k tokens) | 78.1 | 88.9 | 82.8 | 68.0 | 63.3 |

First 5000 test sentences, LIMA pretok pipelines, entity F1
(`eval_ner_conllu.py`; ModEx groups mapped to PER/LOC/ORG/MISC, other
groups ignored):

| Pipeline | fra | eng |
| --- | --- | --- |
| `deepud-pretok` (ModEx rules) | 57.5 | 42.9 |
| `ner-deep-pretok` (RnnNER) | 76.4 | 77.7 |
| rules then RnnNER | 72.5 | 65.8 |
| `ner-fusion-pretok` (RnnNER then rules) | 76.6 | 74.9 |

Rules first block better neural entities (lower precision, other span
conventions than WikiNER's), so `ner-fusion` runs the neural unit first. The
rules then add dates, numbers..., but also re-type neural entities (`Lyon`:
`Location.LOCATION` → `Location.CITY`) and merge some (English PER 88.9 →
85.8; "Barack" + "Obama", two neural B-PER, become one person). The `deepud`
row is `deepud-pretok`; all rows use the gold tokenization. WikiNER's conventions favour the model trained on it: these
figures do not say the rules are worse on other texts.

Known issues:
- the models have no CRF: `B-PER B-PER` for "Barack Obama" happens;
- (pre-existing) ModEx rules in `deepud-pretok` can match across a sentence
  boundary of the input ("Hamburg" + "One" of the next sentence), which moves
  tokens between the output sentences, and the `# text` lines of the pretok
  outputs are garbled.

## Training on GPU

The `ner/` task of deeplima-training-scripts does the same on the cluster for
the 9 languages: download and conversion, a grid on fr and en (hidden dimension
× input dropout, on dev F1), then the final models (`sbatch ner/ner.slurm`),
trained on the embeddings of the tagger of the language's default LIMA zip and
scored on dev and test. pl and pt only have the wp3 WikiNER files.

Final models (December 2026, `--hidden-dim=128 --input-dropout=0.3`), test F1
scored on deeplima's output (results per type in `ner/README.md` of
deeplima-training-scripts):

| deu | eng | spa | fra | ita | nld | pol | por | rus |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 85.2 | 84.5 | 88.2 | 86.6 | 88.9 | 90.1 | 88.4 | 90.0 | 87.8 |

`campaign/hf_release.py` puts each one in its language's default model zip
(`RnnNER/ud/ner-<tri>.pt`), from release v0.5.0. The 7 languages without
ModEx rules use the generic `lima-lp-ud.xml`, which has `ner-deep` and
`ner-deep-pretok`, mapped for their media in `lima-analysis.xml`; its
resources include `MiscellaneousMicros`, which `RnnNER` needs for MISC
entities.

## LIMA pipeline scores of the GPU models (2026-12-09)

The v0.5.0 default zips of the Hub (`aymaralima/deeplima`), installed with
their embeddings, LIMA built from #307 with the configuration of `main` after
#331. Whole WikiNER
test splits (521k-527k tokens, gold tokenization, the same splits as the
cluster: identical gold entity counts), pretok pipelines, entity F1 of
`eval_ner_conllu.py`:

| | deu | eng | spa | fra | ita | nld | pol | por | rus |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `deeplima` CLI (training scripts) | 85.19 | 84.50 | 88.16 | 86.55 | 88.86 | 90.10 | 88.41 | 90.04 | 87.81 |
| `ner-deep-pretok` | 85.25 | 84.46 | 88.10 | 86.53 | 88.94 | 90.01 | 88.36 | 90.04 | 87.82 |
| `ner-fusion-pretok` | | 80.40 | | 85.41 | | | | | |
| `deepud-pretok` (ModEx rules) | | 43.51 | | 58.25 | | | | | |

- `RnnNER` in LIMA gives the scores of the `deeplima` CLI (within 0.1 F1):
  the integration loses nothing.
- In `ner-fusion`, the rules cost 4.1 F1 in English and 1.1 in French on
  WikiNER, mostly on PER (eng 92.5 → 88.1) and LOC (87.3 → 81.5): they merge
  and re-type neural entities (see the 2026-12-07 results). They add dates,
  numbers... that WikiNER does not annotate, so this does not measure what
  they bring on other texts.
- The rules alone find few WikiNER entities (recall 33 eng, 45 fra) and no
  MISC.
- The pipelines with the rules log a few `ConllDumper::process target ... not
  found in segmentation mapping` errors (14 in the 4 runs); they concern the
  dependency heads, not the entities.

## Next steps

1. Better models: an Optuna study; a CRF layer in deeplima's tagger would fix
   the inconsistent IOB sequences.
2. Evaluate on other corpora than WikiNER (e.g. CoNLL-03 for English) before
   choosing the default NER of `deepud`.
