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

## Scores on gold corpora (2026-12-13, #333)

Point 1 of [#333](https://github.com/aymara/lima/issues/333): the same
analyzer, configuration and v0.5.0 models as the WikiNER scores above, on
gold test sets.

### Corpora

| corpus | languages | types | source |
| --- | --- | --- | --- |
| Universal NER v1 (UNER) | eng (EWT, PUD), deu (PUD), por (Bosque, PUD), rus (PUD) | PER LOC ORG | `github.com/UniversalNER/UNER_<treebank>`, test files |
| CoNLL-2002 | spa, nld | PER LOC ORG MISC | `esp.testb`, `ned.testb` |
| CoNLL-2003 | eng | PER LOC ORG MISC | `eriktks/conll2003` (Hugging Face), Parquet test split |

- **No gold set here for fra, ita and pol.** deu has no free CoNLL-2003
  German, so it has UNER-PUD only.
- `ner-fusion` and the rules (`deepud`) exist only for eng and fra, so the
  fusion-against-rules comparison (point 4 of #333) is on English only.
- `deeplima/scripts/gold2conllu.py` writes the gold files in the format of
  `wikiner2conllu.py` (IOB2 in UPOS, one token per line), read by the pretok
  pipelines. UNER tags the syntactic words of UD, while WikiNER, on which the
  models are trained, keeps the German and Portuguese contractions (`zum`,
  `do`): for deu and por, the words of each multiword token are merged back
  into its surface form, from the UD test file of the commit that the UNER
  README names (UNER has its own sentence ids and order: the sentences are
  matched by their words). English WikiNER splits clitics as UD does
  (`do n't`, `'s`): the English UNER files keep their words.
- UNER has no MISC: it is scored with `eval_ner_conllu.py --types
  PER,LOC,ORG`, so the system's MISC entities are not counted as errors. The
  CoNLL sets are scored on all four types, and also on PER, LOC and ORG to
  compare with the rules, which find no MISC.
- Commands, for each test set and pipeline (as for the WikiNER scores):
  `gold2conllu.py uner <x>-ud-test.iob2 uner-<x>-test.conllu [--ud
  <x>-ud-test.conllu]` (or `conll`, `parquet`), then
  `analyzeText -l ud-<tri> -p <pipeline>-pretok --meta udlang:<udlang>
  uner-<x>-test.conllu > out.conllu` and `eval_ner_conllu.py [--types
  PER,LOC,ORG] uner-<x>-test.conllu out.conllu`. The data are not in the
  repository: CoNLL-2003 is under the Reuters license.

### `ner-deep-pretok`, all languages (entity F1)

| test set | tokens | F1 | PER | LOC | ORG | MISC | F1 PER/LOC/ORG | WikiNER test F1 PER/LOC/ORG (all types) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| UNER en_ewt | 25,097 | | 70.3 | 67.7 | 32.7 | | 57.4 | 87.6 (84.5) |
| UNER en_pud | 21,176 | | 89.5 | 75.1 | 57.0 | | 77.3 | 87.6 (84.5) |
| CoNLL-2003 eng | 46,435 | 57.5 | 79.6 | 67.0 | 48.5 | 32.2 | 64.7 | 87.6 (84.5) |
| UNER de_pud | 21,000 | | 81.0 | 74.1 | 45.4 | | 71.7 | 87.6 (85.2) |
| UNER pt_bosque | 25,589 | | 83.0 | 67.5 | 60.4 | | 71.0 | 91.5 (90.0) |
| UNER pt_pud | 21,917 | | 82.7 | 81.5 | 57.6 | | 78.2 | 91.5 (90.0) |
| UNER ru_pud | 19,355 | | 82.0 | 65.7 | 32.8 | | 65.3 | 90.6 (87.8) |
| CoNLL-2002 spa | 51,533 | 65.3 | 86.1 | 69.3 | 61.9 | 16.3 | 70.2 | 90.1 (88.2) |
| CoNLL-2002 nld | 68,875 | 65.4 | 83.3 | 77.3 | 58.4 | 44.4 | 73.6 | 91.9 (90.1) |

### English: neural, fusion and rules (entity F1 on PER, LOC and ORG)

| test set | `ner-deep` | `ner-fusion` | `deepud` (rules) |
| --- | --- | --- | --- |
| UNER en_ewt | 57.4 | 59.7 | 53.3 |
| UNER en_pud | 77.3 | 73.1 | 48.5 |
| CoNLL-2003 | 64.7 | 64.0 | 59.7 |
| CoNLL-2003, with MISC | 57.5 | 58.7 | 55.3 |
| *WikiNER* | *87.6* | *82.7* | *51.2* |
| *WikiNER, with MISC* | *84.5* | *80.4* | *43.5* |

Per type (P/R/F1 in the `.score` files): on UNER en_ewt, fusion gains on
ORG (32.7 → 40.1) and LOC (67.7 → 69.3) and loses on PER (70.3 → 68.0); on
en_pud it loses on all three (PER 89.5 → 83.1); on CoNLL-2003 it gains on
PER and LOC and loses on ORG (48.5 → 42.5). The rules alone have the best
ORG precision on EWT and CoNLL-2003, and a low recall everywhere (41-53).

### What this says

- **The WikiNER scores overestimate the models a lot**: 57-78 F1 on PER,
  LOC and ORG on gold data against 88-92 on the WikiNER test splits. The loss is smallest on
  the English and Portuguese PUD sentences (Wikipedia and news, close to the
  WikiNER domain) and largest on
  web text (EWT) and on CoNLL-2003 (Reuters news with all-caps headlines and
  sports tables).
- **ORG is the weak type everywhere** (33-62), then LOC; PER stays at 70-90.
  On CoNLL-2002 and 2003, MISC is poor (16-44): on CoNLL-2003 the model
  finds 2,050 MISC for 702 gold ones (precision 21.6), on spa 349 for 339
  but mostly wrong ones (16.3); nld is the best (1,099 found, 1,187 gold,
  44.4).
- **The neural models beat the rules** on every English gold set (by 4 to 29
  F1), as on WikiNER, but by much less on EWT and CoNLL-2003.
- **`ner-fusion` is not better than `ner-deep` overall**: +2.3 on EWT, −4.2
  on PUD, −0.7 on CoNLL-2003 (PER/LOC/ORG). With about 1,100 gold entities
  per UNER set, differences of 1-2 F1 are within the noise: only the PUD loss
  is clear, and the EWT gain is not established. Changing which entities the rules
  may touch (point 4 of #333) should be checked on these three sets.
- Better training data (point 2) is the most promising direction: the gap
  between WikiNER and gold data is larger than any difference between the
  pipelines.

### Issues found

- **The pipelines with the rules drop a token** that a ModEx entity skips:
  `two - year - old` gives the NUMEX `two year` and loses the first `-`;
  in `ner-fusion`, `BALANCE - Hartford` becomes one LOC and loses its `-`
  (1-2 tokens per English test set). `eval_ner_conllu.py` now aligns such
  outputs to the gold tokens by their forms and counts the missing tokens
  as O, with a warning. The input token sequence should be kept by
  `ConllDumper`.
- The `ConllDumper::process target ... not found in segmentation mapping`
  errors also appear on these sets (0-166 lines per rules run).

## `ner-fusion` with the rules of the other types only (2026-12-13)

Neural entities plus the rule entities of PER/LOC/ORG/MISC that overlap
none of them (simulated from the `ner-deep` and `deepud` outputs) adds
almost nothing: 25, 10, 63, 363 and 21 rule entities on UNER en_ewt, en_pud,
CoNLL-2003, WikiNER eng and fra, of which 6, 0, 5, 7 and 6 are correct; F1
0-0.4 below `ner-deep`. The gain of `ner-fusion` on en_ewt came from rules
changing neural entities, not from new ones.

So `ner-fusion` now runs `SpecificEntitiesModexAfterNeural` (numbers, units,
dates, numex, events, products) instead of `SpecificEntitiesModexAfterPos`:
the person, location and organization rules are not applied. Entity F1
(PER/LOC/ORG for UNER and CoNLL-2003, all four types for WikiNER):

| test set | `ner-deep` | old `ner-fusion` | new `ner-fusion` |
| --- | --- | --- | --- |
| UNER en_ewt | 57.4 | 59.7 | 57.6 |
| UNER en_pud | 77.3 | 73.1 | 77.2 |
| CoNLL-2003 | 64.7 | 64.0 | 65.3 |
| CoNLL-2003, with MISC | 57.5 | 58.7 | 58.2 |
| WikiNER eng | 84.5 | 80.4 | 84.4 |
| WikiNER fra | 86.5 | 85.4 | 86.2 |

The dates, numbers... are still added (e.g. CoNLL-2003: 4,450 Numex and 594
DateTime). The remaining rules still take some neural entities: on WikiNER
fra, product rules re-type MISC tokens (`Unix`, `Linux`, `TGV`: 274 tokens,
a finer type rather than an error), number rules take the `7` of `7 World
Trade Center` (74 tokens) and date rules read the planet `Mars` as the month.

**Protected neural entities.** `RnnNER` now marks its entities
(`CreateSpecificEntity::setProtectEntities`, a `ProtectedEntity` annotation),
and `CreateSpecificEntity` does not re-type a match made of a protected
vertex alone. Larger matches are still allowed, so the rules can build on
neural entities (`festival de <Location.LOCATION>` → EVENT). The PER/LOC/ORG/
MISC entities of `ner-fusion` are then those of `ner-deep`:

| test set | `ner-deep` | `ner-fusion`, other types | + protected entities |
| --- | --- | --- | --- |
| UNER en_ewt | 57.4 | 57.6 | 57.4 |
| UNER en_pud | 77.3 | 77.2 | 77.3 |
| CoNLL-2003 | 64.7 | 65.3 | 64.7 |
| WikiNER eng | 84.5 | 84.4 | 84.5 |
| WikiNER fra | 86.5 | 86.2 | 86.5 |

The CoNLL-2003 gain of the unprotected version came from number rules
turning wrong neural entities into equally wrong NUMBERs (`1995 World Cup`,
gold MISC `World Cup`, became a NUMBER of value 0; cricket score lines),
not from real corrections. What still changes neural entities on WikiNER fra:
a few larger events and dates (`Révolution allemande de novembre 1918`).

## Training data: WikiNEuRal (2026-12-17, #333 point 2)

[WikiNEuRal](https://huggingface.co/datasets/Babelscape/wikineural) has the 9
WikiNER languages and the same 4 types, built from Wikipedia with a neural
annotation of the links. For the 6 languages with gold sets, models were
trained on WikiNEuRal and on WikiNER + WikiNEuRal, with the settings of the
released models (hidden 128, input dropout 0.3): only the data change.
Scripts: deeplima-training-scripts `ner/wikineural.py`, `ner/corpora.slurm`,
`ner/corpora.py report` (branch `ner-corpora-333`). The models tag the gold
tokens with `deeplima` directly: for the released English model this gives
63.8 / 57.6 / 77.4 on CoNLL-2003 / EWT / PUD, against 64.7 / 57.4 / 77.3
through `ner-deep-pretok` above. The gold sentences were removed from the
training data (at most 3 per language). One training per cell (no seeds).

Entity F1 on PER, LOC and ORG:

| gold set | v0.5 (WikiNER) | WikiNEuRal | WikiNER + WikiNEuRal |
| --- | --- | --- | --- |
| de UNER PUD | 71.4 | 68.8 | **73.8** |
| en CoNLL-2003 | 63.8 | **68.1** | 67.1 |
| en UNER EWT | 57.6 | 59.4 | **60.4** |
| en UNER PUD | 77.4 | 76.5 | **78.8** |
| es CoNLL-2002 | 70.0 | 68.3 | **70.3** |
| nl CoNLL-2002 | 73.6 | 72.0 | **76.1** |
| pt UNER Bosque | 71.3 | 72.8 | **76.1** |
| pt UNER PUD | 78.2 | 79.8 | **80.1** |
| ru UNER PUD | 64.6 | 65.2 | **67.6** |
| mean | 69.8 | 70.1 | **72.3** |

On all types (the CoNLL sets have MISC): en 56.3 / 62.9 / 61.3, es 64.9 /
64.4 / 66.2, nl 65.6 / 65.4 / 69.0.

- **WikiNER + WikiNEuRal beats the released models on all 9 gold sets**, by
  2.5 F1 on average (+0.3 in Spanish to +4.8 on Bosque). A single set of
  about 1000 entities moves by 1-2 F1 between trainings, but the gain has the
  same sign everywhere.
- **WikiNEuRal alone is not better than WikiNER** (mean 70.1 against 69.8):
  better in English, Portuguese and Russian, worse in German, Spanish and
  Dutch. The gain comes from having both.
- The silver test splits say little: each model wins on its own corpus'
  test (WikiNEuRal models 94-95 on the WikiNEuRal test, below 90 on gold),
  and the combined model loses 1-2 F1 on the WikiNER test while it gains on
  every gold set.

**License.** WikiNEuRal is CC BY-NC-SA 4.0 ("non-commercial research purposes
only"). A model trained on it, the combined one included, takes that license.
LIMA's code is MIT and the models are data it loads, so this is possible, but
in the default zip of a language it would mark the whole zip (tokenizer,
tagger, parser) non-commercial in `hf_release.py`. The way to release it is a
separate, optional package (e.g. `ner-wikineural-<tri>`) with its own
CC BY-NC-SA card, replacing `RnnNER/ud/ner-<tri>.pt` when installed; the
default zips keep the WikiNER model. To be decided, with CEA's legal office.

## Decoding, CRF and word shape (2026-12-19, #333 point 3)

Branch `ner-crf-333`:

- **IOB2-constrained Viterbi decoding** (inference only): an I-X follows a
  B-X or an I-X, restarted at each sentence end. The released argmax models
  output an invalid I- for 14 to 34% of their I- tags on the gold sets.
- **Checkpoint on dev entity F1** (with that decoding) instead of tag
  accuracy, for IOB2 outputs.
- **`--crf`**: learned transition scores trained with the CRF likelihood.
- **`--shape-dim N`**: a trainable embedding of the word shape (case pattern,
  digits, hyphen), next to the fastText vector. Older deeplima versions load
  such a model and tag garbage: shape models need a new models release and a
  minimum LIMA version. deeplima now refuses a model whose input size differs
  from its features.

Same tagging speed for all (about 127,000 tokens/s on CoNLL-2002 nl).

### In-domain: CoNLL-2002 (local CPU, test F1 on all types)

| | es | nl |
| --- | --- | --- |
| checkpoint on accuracy, argmax | 78.5 | |
| same model, constrained Viterbi | 82.6 | |
| checkpoint on entity F1 (3 seeds) | 83.1 (82.4–83.8) | 83.2 (82.8–84.1) |
| + word shape (3 seeds) | 83.6 (83.1–84.5) | 84.9 (84.8–84.9) |
| CRF (1–2 runs) | 81.9, 83.5 | 84.3 |
| CRF + word shape (1 run) | 84.2 | 83.1 |

Lample et al. 2016 (BiLSTM-CRF, character features): es 85.75, nl 81.74.

### Gold sets, trained on WikiNER(+WikiNEuRal) (cluster, PER/LOC/ORG F1)

`ner/corpora.slurm` tasks 18-41 of deeplima-training-scripts, image
`aymara/lima-ubuntu22.04-fia:sha-b50e9d5`. Single runs; two trainings of a
same setup differ by up to about 1.8 F1 on a set.

| | v0.5 | v0.5 Viterbi | W+W | W+W Viterbi | W+W F1 | W+W F1 + shape |
| --- | --- | --- | --- | --- | --- | --- |
| de UNER PUD | 71.4 | 74.5 | 73.8 | 75.4 | 74.2 | 75.0 |
| en CoNLL-2003 | 63.8 | 67.7 | 67.1 | 70.0 | 72.2 | 70.2 |
| en UNER EWT | 57.6 | 62.4 | 60.4 | 63.5 | 64.8 | 65.7 |
| en UNER PUD | 77.4 | 78.9 | 78.8 | 80.0 | 80.3 | 79.9 |
| es CoNLL-2002 | 70.0 | 73.8 | 70.3 | 73.1 | 74.1 | 73.8 |
| nl CoNLL-2002 | 73.6 | 77.1 | 76.1 | 77.9 | 78.4 | 78.6 |
| pt UNER Bosque | 71.3 | 74.1 | 76.1 | 79.1 | 78.3 | 79.9 |
| pt UNER PUD | 78.2 | 80.1 | 80.1 | 81.0 | 81.4 | 81.5 |
| ru UNER PUD | 64.6 | 65.7 | 67.6 | 68.0 | 68.9 | 68.9 |
| **mean** | **69.8** | **72.7** | **72.3** | **74.2** | **74.7** | **74.8** |

W+W: WikiNER + WikiNEuRal (non-commercial). Viterbi: the same model decoded
with the constraints. F1: trained again with the new trainer (checkpoint on
dev entity F1, decoded with the constraints).

- **Constrained decoding** gains 2.0 to 2.9 F1 on average, on every set, for
  free.
- **Choosing the checkpoint on entity F1** adds about 0.5 on average (single
  runs: within the noise per set).
- **The word shape** adds nothing measurable on the gold sets (+0.1 on
  average): the fastText subword vectors are cased and already carry most of
  it. In-domain it helped in Dutch only.
- **The CRF** adds nothing once decoding is constrained (not run on the
  cluster).
- From the released models: 69.8 to 74.8 (+5.0) with W+W, constrained
  decoding and the F1 checkpoint. In-domain the network is at the level of the
  BiLSTM-CRF of 2016; the remaining gap on the gold sets comes mostly from the
  training data (Wikipedia, its own annotation conventions).

## Next steps

1. Better training data: WikiNER + WikiNEuRal gains 2.5 F1 on the gold sets
   but is non-commercial (above). Still open: a gain without NC data (UNER
   train splits, CC BY-SA, only en and pt among the 9 languages, no MISC); fr,
   it and pl have no gold set to check on.
2. Better models: constrained decoding and the F1 checkpoint (above) to
   release; the word shape and the CRF stay options. Still open: an Optuna
   study (hidden size, layers, dropout, learning rate).
3. `ner-fusion`: done (other types only, protected neural entities).
