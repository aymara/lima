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
  (for `ner-fusion`), `$lang` in the model name, default type mapping.
- `ner-deep`, `ner-deep-pretok`, `ner-fusion`, `ner-fusion-pretok` defined for
  `ud-eng` and `ud-fra` and mapped in `lima-analysis.xml` (instead of the
  dangling `ud` entries). `ner-fusion` runs the ModEx rules, then `RnnNER` on
  the tokens they left.
- `ud-eng` loads `Miscellaneous-modex.xml/resources-ud-eng`.

## Next steps

1. Publish the eng/fra models (a lima-models release asset per language) and
   teach `lima_models.py` to install `RnnNER/ud/ner-<lang>.pt` with a
   language's models.
2. The other WikiNER languages (de, es, it, nl, pl, pt, ru): check that each
   has a tokenizer/tagger model and its embeddings, convert, train, evaluate.
   Their `ud-<lang>` media have no ModEx resources: they need `RnnNER`
   pipelines with only the entity groups (`entities` modules and `*Micros`).
3. Re-run the ModEx rules on the same test split to compare with the neural
   and fusion pipelines (the figures of `ner.md` are on the whole wp2 file
   with the legacy media).
4. Document `ner-deep`/`ner-fusion` in `docs/guides/ner.md`.
