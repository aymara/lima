# Training neural models

The neural models used by LIMA are trained with the applications of the
in-tree `deeplima` library, on
[Universal Dependencies](https://universaldependencies.org/) treebanks and
[fastText](https://fasttext.cc/) word embeddings. Trained models are published
in [aymaralima/deeplima](https://huggingface.co/aymaralima/deeplima).

## Training applications

Built and installed with LIMA (sources in `deeplima/apps/`):

| Application | Trains or produces |
| --- | --- |
| `deeplima-train-segm` | Tokenizer and sentence splitter |
| `deeplima-train-tag` | PoS tagger and morphological features (UPOS, XPOS, FEATS) |
| `deeplima-train-lemmatization` | Lemmatizer |
| `deeplima-gen-lemm-dict` | Lemma dictionary cache used alongside the lemmatizer |
| `deeplima-mwt-dict` | Multiword token dictionary |
| `deeplima-train-dp` | Labeled dependency parser |
| `deeplima` | Standalone analyzer running the trained models, outside LIMA's pipelines |

Run each application with `--help` for its options.

Since LIMA 4.0.0, `deeplima-train-lemmatization` evaluates the model on the
dev set after each epoch (the accuracy of the lemmas entirely right). It
saves the model only when this accuracy improves (or stays the same with a
lower loss), lowers the learning rate otherwise, and stops after
`--max-epochs-without-improvement` epochs without improvement (default 10)
or at `--maxepoch`. It used to save the model of the last epoch.
`deeplima/scripts/train_ud_tagging.sh` is an example of tagger training on a UD
treebank.

## Parser inputs

The dependency parser takes as input, besides the word embeddings, the tags
the tagger produces: UPOS, XPOS and morphological features. It is trained on
the gold values of the treebank, and at analysis time it receives the tagger's
outputs: a feature the tagger does not produce is then unknown to the parser,
with a warning. Train the parser on the features of the tagger it will run
with by giving `deeplima-train-dp` that tagger:

```bash
deeplima-train-dp -t train.conllu -d dev.conllu -e embeddings.ftz -n parser \
    --tagger-model tagger-fra-UD_French-GSD.pt
```

Without a tagger, `--input-features` gives the list (default
`*form,upos,feats,xpos,-Typo,-Foreign`): `form`, `upos`, `xpos`, `feats` (all
the FEATS keys of the training data), a single FEATS key (e.g. `Gender`), or
`-<key>` to leave out a FEATS key.

## Using a trained model in LIMA

Copy the model to the resources directory, named after the treebank
identifier used at analysis time:

| Model | Destination |
| --- | --- |
| Tokenizer | `RnnTokenizer/ud/tokenizer-<treebank>.pt` |
| Tagger | `RnnTagger/ud/tagger-<treebank>.pt` |
| Lemmatizer | `RnnLemmatizer/ud/lemmatizer-<treebank>.pt` (and optionally `.dic`, and `.rules`, the edit rules of `deeplima-gen-lemm-dict --rules`) |
| Dependency parser | `RnnDependencyParser/ud/dependencyParser-<treebank>.pt` |

where `<treebank>` is e.g. `fra-UD_French-MERGE`. Then analyze with
`analyzeText -l <treebank> -p deepud` (see [Language models](../usage/models.md)).
