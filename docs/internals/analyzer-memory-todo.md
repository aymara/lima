# Memory of a deepud analyzer: what is left to reduce (TODO)

Not urgent. Follow-up of issue #206 (2026-12-07), after #287 (one fastText
model per file in the process) and #288 (analyzeText no longer adds the `ud`
media to a `ud-<lang>` one).

## Where the memory goes

One `LimaAnalyzer("ud-eng", "deepud", …, "udlang:eng-UD_English-EWT")`,
measured with heaptrack after #287: 2.51 GB of heap, 2.63 GB of RSS. The
mapped library code (libtorch included) is only about 100 MB of RSS.

| Part | Size | Where | Needed? |
|---|---|---|---|
| Tagger: precomputed first-layer projections, 3 buckets × 65,536 words × 1,024 floats | 805 MB | `WordSeqEmbdVectorizerWithPrecomputing::precompute` (`deeplima/include/deeplima/eigen_wrp/word_seq_embd_vectorizer.h`), called by the `TokenSequenceAnalyzer` constructor | A speed trade-off: its size can be tuned |
| fastText model: dictionary (2.04 M words), subword lists, input matrix | ~645 MB | `fasttext::FastText::loadModel` | Yes: the cost of the format |
| fastText output matrix (131 MB) and `NegativeSamplingLoss` (67 MB) | ~200 MB | the Eigen `FastTextVectorizer` loads with `loadOutput=true` (`deeplima/include/deeplima/fastText_wrp/fastText_wrp.h`) | No: `getWordVector` only uses the input matrix |
| Parser: its own `StringIndex` of all the fastText words | ~235 MB | `GraphDpImpl::init` → `get_words` (`deeplima/include/deeplima/dependency_parser.h`) | Apparently not: `RnnDependencyParser::process` replaces it with the tagger's at the first analysis (`setStringIndex`) |
| Tagger: `StringIndex` of all the fastText words | ~235 MB | `TaggingImpl::init` → `get_words` (`deeplima/include/deeplima/tagging/impl/tagging_impl.h`) | Partly: the precomputing only uses the first 196,608 entries; the other words are added when met |
| The rest (models, lemmatizer, ModEx rules…) | ~390 MB | many small allocations | Not itemized |

## TODO, easiest first

- [ ] **A. Embeddings without their output matrix** (about −200 MB). Load
  with `loadOutput=false` in the Eigen specialization of
  `FastTextVectorizer`, as the generic (training) one already does. Check
  that `buildModel` does not need the output matrix.
- [ ] **B. No word index of its own for the parser** (about −235 MB). First
  find why `GraphDpImpl::init` fills it (does anything use it before
  `setStringIndex`?).
- [ ] **C. Tagger word index: only the precomputed words** (about −200 MB).
  Feed the first `NUM_BUCKETS_PRECOMPUTED × bucket_size` words of the
  dictionary instead of all of them.
- [ ] **D. Fewer precomputed words, or a configurable number** (up to −537 MB
  with one bucket instead of three). Each word costs 4 KB, for an
  input projection of 1,024 × 128 multiply-adds that is cheap to compute.
  Measure the speed (EWT test, `analyzeText`) before choosing.

With A to C an analyzer would take about 2.0 GB, and about 1.5 GB with D.

## How to check a change

- Peak memory and time: `/usr/bin/time -v analyzeText -l ud-eng -p deepud
  --meta udlang:eng-UD_English-EWT en_ewt-ud-test.txt` (7.23 GB / 45.7 s
  before #287, 4.70 GB / 20.0 s with it, 3.13 GB / 12.4 s with #288).
- The CoNLL-U output must stay byte-identical.
- Per analyzer, and memory released after deletion: create, analyze, delete
  `LimaAnalyzer` in a loop, then `malloc_trim(0)` and read `VmRSS`.
- Where it goes: `heaptrack` on such a program, then `heaptrack_print
  --print-peaks 1 --merge-backtraces 1`.

## Not a problem

The tagger caches the projection of each word it meets that it did not
precompute, in new 268 MB buckets, without bound. In practice the growth is
small: one analyzer went from 2.63 to 3.08 GB over the 961,000 words of the
English UD treebanks analyzed in 50-line batches. `analyzeText` on a 5 MB
file peaks at 8.5 GB because the whole file is one document.
