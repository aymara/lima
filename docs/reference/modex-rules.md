# ModEx rules format

*Initial author: Romaric Besançon.* For a step-by-step introduction, start with
the [Writing a ModEx](../guides/writing-a-modex.md) guide.

## Goal

LIMA Modules of Extraction (or Modex) are used to recognize sequences of tokens in the text being analyzed and to take appropriate actions. They are composed of three kind of elements:
* A XML configuration file describing the types of the elements to find and several other parameters. See the dedicated page for details;
* Optionaly dynamicaly loadable libraries or [Python modules](#constraints-and-actions-in-python) implementing rules constraints and actions;
* Binary representations of the rules allowing to recognize sequences of tokens.

The purpose of this document is the definition of the rules declarative format that is then compiled into the binary representation. This recognition is based on a format of regular expressions that allows the construction of automatons for the recognition of particular expressions. These automatons are used in linguistic processing for:
* Recognition of idioms;
* Recognition of specific entities such as numbers, dates and named entities;
* The dependency relationships extraction for parsing.

## Rules specification

### Needed rules expressiveness

The elements that the rules must be able to describe for the recognition of the targeted phenomenons are:
* A _trigger_: it is the element (token) that will initiate the recognition process when it appears in a text; the author should chose it as the least common element or the most characteristic expression considered, to avoid too many triggers that do not succeed. It is not necessarily at the beginning of the expression.
* Preceding and following _contexts_ defining the expressions around the trigger. We often use the terms "left" and "right" in reference to languages being read left to right (LTR). These contexts are defined using a formalism similar to regular expressions. The elements needed to define these contexts are:
* Recognition units: they can be virtually any property (or a combination of properties) associated with a token after morphological analysis or after disambiguation. In practice, the properties that we think are _a priori_ interesting for defining the rules are:
  * Simple words: recognition is then done on the surface form (direct form of the word in the text or one of its variant spellings obtained during the morphological analysis);
  * Grammatical categories alone, e.g. to take into account the inclusion of one or more adjectives;
  * Standardized forms of words: the correspondence will then be with all inflected forms of the worf (the grammatical category of the word must necessarily be specified, e.g. "door" will not accept the same inflections if noun or verb); 
  * Classes, which include a number of words or items (in a list). For example, proper names announcers like "Dr" or "Mr"; 
  * Other properties can also be considered, such as semantic or morphological traits (initial capital letter, for example), or constraints on numerical values;
  * Named entity types.
* Operations on these units (usual regular expressions operations):
  * Words grouping such as "de la" (in French) can be considered as a group to handle as a unit;
  * Alternatives for units or groups: "M." or "Sir";
  * Cardinalities on the occurrence of a unit or group: we can introduce one or two adverbs in a composed verbal form, but not more than three. We may also need to specify an unlimited cardinality (the limit will then be the limit of the sentence or text, depending on usage);
  * Optional units or groups: This property is a special case of cardinality (at least 0, at most 1 case), but it is kept for easier writing;
  * Negation of a unit or group: we may want to express a unit is matching if it misses some property (eg, any word except for a dot).
* The _type_ of the recognized expression;
* The _normalized form_ of the expression (for some entities whose standardized form needs to be computed, such as numbers or dates, a code to indicate the type of standardization may also be considered);
* The _boundaries of the recognized expression_ or the indication of what words among those recognized are not part of the recognized expression: triggers and contexts can help to recognize or describe an entity, without being part of this entity;
* Additional _constraints_ on some elements or between elements can have to be specified (_e.g._, gender, number or person agreement constraints);
* Optional indication of the expression head word. This indication is particularly useful for idioms. An idiom can indeed be flexed and linguistic properties associated with the expression as a whole will be those of the head of the expression (for example, the reflexive form _se trompait_ (French) should be recognized as a verbal form at the _imparfait de l'indicatif_ tense, the head word being _trompait_;
* An indication of the _application relativity_ of the rule is also useful idioms. This indication is intended to indicate whether the recognition of the rule is absolute (_e.g._ _au fur et  à mesure_ is _always_ an idiomatic expression) or if it is a possibility that will have to be disambiguated later (_rendez-vous_ may be a compound word or a verb followed by a pronoun);
* The possibility to indicate the negation of a specific entity type: if the rule applies then no other rules of the specified type will be applied (allows to better structure the rules and to bypass easily some problems).

## Header

Before rules, a header specifies some metadata
* Encoding of the file. For example: `set encoding=utf8`. Supported values are `utf8` and `latin1` (the default);
* Modex used by the rules. For example: `using modex DateTime-modex.xml,Numex-modex.xml`;
* Modex groups to use, avoiding to prefix their entities with the group name. For example: `using groups DateTime,Numex`;
* Default action setting. By specifying a default action, this one will automatically be added to all the rules. For example: `set defaultAction=>CreateSpecificEntity()`.

## Rules Format

The main separator of the rule is the colon: "_:_". A rule is defined by the following kind of expression:

    <trigger> ':' <left context> ':' <right context> ':' <expression type> ':' <standardized form>
    '+' < constraint >
    ...
    '=>' < action on success >
    ...
    '=<' < action on failure >

Both the _`<left context>`_ and _`<right context>`_ use the formalism defined in the previous section. Constraints express properties holding between tokens matched by the rule (_e.g._ gender or number agreement) and actions are things to be done in case  of success or failure (_e.g._ creating a names entity or a dependency relation).

### Automaton formalism for describing contexts

#### Single units

| **Units**                | **Examples**     |
| ------------------------ | ---------------- |
| Simple word              | `cats`           |
| Tag                      | `$NC`            |
| Lemma normalized form    | `cat$NC`         |
| Morphological Properties | `t_alphanumeric` |
| Classes                  | `@Surnames`      |
| Subautomatons            | `%NounGroup`     |
| Named entity types       | `<TypeName>`     |
| Any word                 | `*`              |
| Regular expression       | `re"ing$"`       |

##### Regular expressions

A unit `re"<regex>"` matches the tokens whose surface form matches the
regular expression (Perl-compatible syntax, as `QRegularExpression`, with
Unicode properties: `\w`, `\d`... cover all scripts). The regex is searched in
the form, it is not anchored: use `^` and `$` to match the beginning or the end
of the form, and `(?i)` to ignore case. For example, the following rule
recognizes the tokens ending with "ing", and the second one a four-digit number
after "the":

    re"ing$":::GERUND:
    the::re"^\d{4}$":YEAR:

Inside the quotes, the characters of the rules syntax (`:`, spaces, `(`, `|`,
`{`, `$`, `@`...) are not interpreted: they belong to the regex. Write `\"` for
a quote; the other escape sequences are given unchanged to the regex. A regex
unit takes the modifiers of the other units (`[re"\d"]`, `^re"\d"`,
`&re"^chien"`, `re"x+"?`, `re"x+"{1-2}`), can be used as trigger, in contexts
and in the patterns of subautomatons, but not in classes. `re"` only begins a
regex at the beginning of a unit (after a space, `(`, `|`, `[`, `^`, `&`, `:`
or `=`): `Pierre"` is still a word. An unclosed or invalid regex is an error of
the compilation of the rules, with its location.

Matching a regex costs more than finding a word: a word trigger is found in an
index, while each regex trigger is tested on every token of the text. Use a few
regex triggers, or put the regex in the context of a rule with a word or a
category as trigger, where it is only tested when the trigger matches.

##### Grammatical categories (part of speech tags)

Grammatical categories (or part-of-speech tags or tags) are defined using the symbolic codes internal to the system. The category can specify a macro-category only or a macro-category/micro-category pair separated by a hyphen. Examples: `$NC` or `$NC-NNS` are correct tag specifications.

##### Classes

Classes are explicitly defined in the rules file or an external file with the list of elements of the class. The syntax for defining a class of words is simply `@class=(unit1,unit2,unit3,...,unitn)` The elements can be any unit defined in the previous section. The comma is the separator between the elements. There is no space after the comma but line breaks are allowed. For parsing, the definition of tags classes is possible. Note that very large classes (like thousands of place names for example) can be very efficiently parsed, but only when containing only simple strings. Very large classes containing categories or morphological properties will take a very long time to compile (due to a combinatorial explosion).

To load classes defined in an external file, use the `use` keyword with a relative path   to the file:

    use filename.classes
    
#### Subautomatons

One can define a pattern and use it in several rules. For example:

    define subautomaton NounGroup {
      pattern=$DET? ($ADV{0-2} $ADJ|$NC|$NP|$CONJ-CC){0-n} @Substantif
    }
    
    $PREP:%NounGroup:%NounGroup:SYNTACTIC_RELATION:
    ...

A subautomaton is known from its definition to the end of the file. If two
subautomatons have the same name, the first definition is used and the second
one is ignored, with a warning.

To share subautomatons between several rules files, put their definitions in a
separate file and load it with `use subautomatons` (one or more file names,
separated by commas, found like the files of `use`):

    use categoriesClassesDeclaration-fre.txt
    use subautomatons common-subautomatons-fre.txt

    $PREP:%NounGroup:%NounGroup:SYNTACTIC_RELATION:
    ...

Such a file contains only subautomaton definitions and comments. Its
definitions are read as if they were written in the rules file at the place of
the `use subautomatons` line: they can use the classes and the subautomatons
already defined at this point (load the classes before the subautomatons that
use them), and the file is read with the encoding of the rules file. An error in
this file is reported with its location in this file, followed by the file and
line that use it (`file common-subautomatons-fre.txt, line 12, included from
file rules-fre-heterodeps.txt, line 19: ...`). The files included with
`include` are compiled independently: they must load the subautomatons they
use themselves.

#### Named entity types

Entities can contain other entities. For example, a measure can be defined as a number followed by a unit. If we have the named entity types NUMBER, UNIT and MEASURE, we can write the rule:

    <NUMBER>::<UNIT>:MEASURE:

#### Morphological properties

Morphological properties are described by the types given to linguistic units by the tokenizer.

Type names are prefixed (by convention in the tokenizer) with `t_`. This prefix is used as to directly recognize the type names in the rules. These types correspond to the values in parentheses in the language tokenizer automaton.

For example, the types defined by the French tokenizer are:

|    |     |     |     |
|--- | --- | --- | --- |
| `t_acronym`       | `t_alphanumeric`   | `t_capital`         | `t_capital_1st`   |
| `t_capital_small` | `t_cardinal_roman` | `t_comma_number`    | `t_dot_number`    |
| `t_fraction`      | `t_integer`        | `t_ordinal_integer` | `t_ordinal_roman` |
| `t_pattern`       | `t_sentence_brk`   | `t_small`           | `t_word_brk`      |

#### Indication of the head of an expression

The head of an expression is indicated by the character _`&`_ before the unit identified as the head.

_Example: _

    abondance:&corne$NC d'::IDIOM:corne d'abondance

#### Constraints on numerical values

such constraints are particularly useful for the recognition of dates. They focus on digital forms of numbers and can indicate the desired specific value or range of desired values (between _m_ and _n_), with the following notation: `t_integer=n` or `t_integer>m<n`.

#### Operations on single units

The following table gives the possible operations. Elements noted _elt_ are either words or groups (sequences or alternatives).

| _Operations_ | |
| --- | --- |
| sequence (one after another) | `(elt1 elt2 ...)` | 
| alternative (one or the other) | `(elt1 \| elt2 \| ...)` |
| optional element | `elt?` |
| cardinality of the occurrence of an element between _i_ and _j_ times | `elt {i-j}` |
| cardinality of the occurrence of an element between _i_ and an infinite number of times | `elt{i-n} or (...){i-n}` |
| negation of a unit (the negation of a group is not handled, it should be avoided) | `^unit` |

#### Boundaries of the expression

Sometimes, one wants to use some tokens in the rules because they are useful to indicate a context but they must not be part of the recognized expression. This is indicated by surrounding these portions of expressions by square brackets `[...]`. These brackets can be placed around single units or complex expressions: a complex expression is a group, as if it were enclosed in parentheses (`[word1 word2]` is `[(word1 word2)]`, whose elements are designated by `left.1.1` and `left.1.2` when it is the first element of the left context), as in the following example:

```
[(word1 word2 (@A|$NOUN))]
```
Failing to put the expression in parentheses will lead to a message error "got confused while reading expression".

The trigger itself can be excluded from the recognized expression. This is also indicating by placing brackets around it.

### Type of the expression

The list of possible types is defined in the Modex defintion XML file.

The type of the expression field may also contain additional information:
* Linguistic properties associated with the recognized term: these properties are useful when the recognition of the expression allows the creation of a new token (this is the case with idiomatic expressions). The combination of linguistic properties is done by adding the "$" sign after the type of the expression, followed by the code of linguistic properties (this must be a numeric code, but compilation scripts allows to use a symbolic code _à la_ Grace, like `IDIOM$Ncms`);
* Relativity of the rule application (also useful for idioms). Adding `ABS_` in front of the expression makes it absolute. It is always true regardless of context, then the new token will directly replace the recognized ones without letting the disambiguer make the choice;
* Negation of the type: Adding `NOT_` before the type of the expression is used to indicate that if the rule applies, then no other rule of the indicated type will be applied with this trigger.

Some of the types of expressions defined for the standard named entities are:

| | |
| --- | --- |
| `NUMBER` | for numbers |
| `TIME` | for hours |
| `PERSON` | for person names |
| `LOCATION` | for place names |
| `ORGANIZATION` | for names of organizations |
| `PRODUCT` | for product names  |
| `EVENT` | for events |

For idioms, only one type is defined: `IDIOM`.

For parsing, there is also only one type: `SYNTACTIC_RELATION`. The actual type of the relation is a parameter of the `CreateRelationBetween` action constraint. Here is a partial list of these types:

| | |
| --- | --- |
| `DETSUB` | Relationship between a determiner and asubstantive (the -> chat). Replaced now by the Universal dependency `det` |
| `ADJPRENSUB` | Relationship between prenominal adjective and noun (beau -> chat) |
| `COMPADJ` | Adjective complementer |
| `COMPADV` | Adverb complementer |
| `ADVADJ` | Relation between an adverb and the adjective it modifies |
| `ADVADV` | Relation between two adverbs |
| `SUBADJPOST` | Relationship between a noun and a postnominal adjective (chat <- noir) |
| `COMPDUNOM` | complementary relationship name (cat <\ - Pierre in "Cat Stone") |
| `SUBSUBJUX` | Two juxtaposed nouns in French |
| `TEMPCOMP` | Compound time (now replaced by the Universal Dependencies aux and auxpass) |

### Standardized form of the entity

The normalized form of the expression is simply given as a string.

### Constraints and actions

Constraints or actions may be attached to the expression recognition rules. Constraints can focus on one or two elements of the rule. They correspond to a function whose arguments are these one or two focus nodes. They return a boolean. Actions are functions called at the end of the application of the rule, depending on the success of the rule (if the term was recognized or not). They can use the result of the rule and, for some of them, an element of the match (see below).

Note that constraints are applied during the rule testing. Thus, if they are supposed to have side effects, this side should be cancelable by the failure action and validated only by the success action. For example, in parsing, the `CreateRelationBetween` constraint prepares a new relation, which is really added by the `AddRelationInGraph` action canceled by the `ClearStoredRelations` action.

While testing a rule, the automaton explores all the paths of its repetitions
(`*{0-n}`) to find the longest match: a constraint is also verified on elements
of paths that are not the match. A function that only records an element of the
rule must therefore be an action, applied once to the elements of the match.
This is the case of `AddTemplateElement`, which fills the
[event templates](process-units/events.md#event-templates)
([#69](https://github.com/aymara/lima/issues/69)):

    <A>::*{0-n} <B> *{0-n} <B>:EVENT:
    =>AddTemplateElement(trigger,"a")
    =>AddTemplateElement(right.2,"b")
    =>AddTemplateElement(right.4,"c")
    =>CreateEventTemplate("a")
    =<ClearEventTemplate()

On `<A> bla <B> bla <B> bla <B>`, `c` is the last `<B>`, as in the match. Written
as a constraint (`+AddTemplateElement(right.4,"c")`), it would be the second
one, the first one on which the constraint was verified, and an element of an
optional group could be added even when the group is not in the match.

A role of a template keeps at most as many elements as its cardinality: 1 by
default, else the value given to the role in the `cardinalities` map of the
template definition (`EventTemplateDefinitionResource`). An element added to a
role that already has this number of elements is ignored and an error is logged
([#72](https://github.com/aymara/lima/issues/72)). A role defined twice in the
`templateElements` map of the definition keeps its last type, and an error is
logged too.

Following the rule expressions (or in the following lines), constraints begin with `+` and are written:

    +constraintName (elt1, elt2 "complement")

or

    +constraintName (elt, "complement")

In the first case, _elt1_ and _elt2_ on which the constraint should hold. The _complement_ (in double quotes) is optional and can be used to pass additional information to the function.

In the second case, _elt_  is the only element on which the contraint holds.

The elements are identified by their position in the rule, in two steps: First, the context, which can be _right_ (right context) _left_ (left context) or _trigger_ (the trigger) and then the position of the token in the context using a dot notation to recursively indicate the embedded element.

Example accessing the third element of the second element of the left context (the head noun of  the noun group):
    @Copule:@OpenQuot %NounGroup (@Adjectif){0-n} @ClosQuot:(@Adverb){0-2} @PastParticiple:SYNTACTIC_RELATION:
    +!GovernorOf(left.1,"ANY")
    +SecondUngovernedBy(left.2.3,right.2,"ANY")
    +CreateRelationBetween(left.2.3,right.2,"SUJ_V")
    =>AddRelationInGraph()
    =<ClearStoredRelations()

A group (`(...)`) or a sub-automaton is one element of its context, whatever it
contains and wherever it is: `left.2.3` is the third element of the pattern of
`%NounGroup`, the second element of the left context, and it would be
`left.1.3` in `@Copule:%NounGroup:...` as in `@Copule:%NounGroup @ClosQuot:...`.

!!! note "Rules written for LIMA 3.2 and before"
    The compilers of LIMA 3.2 and before were inconsistent
    ([#43](https://github.com/aymara/lima/issues/43)): a group or the pattern of a
    sub-automaton could be flattened into the context when a `|` came after its
    beginning (`right.3` instead of `right.1.3`), and a sub-automaton followed or
    preceded by other elements had an additional level (`right.1.1.3` instead of
    `right.1.3`). Rules written around these behaviours must be updated: the
    compiler now reports most of them as errors (`trying to get a subpart in a
    unit element`, `subpart index ... out of group`), but an index into a
    flattened group may silently designate another element.

Instead of a number, an element of a sub-automaton can be designated by a name
defined in the sub-automaton with a `name=position` line (or `index name=position`),
so that the rules do not depend on the structure of its pattern:

    define subautomaton NounGroup {
      pattern=$DET? ($ADV{0-2} $ADJ){0-2} ($NC){0-2} $NC
      head=4
    }

    @InfinitiveVerb::%NounGroup:SYNTACTIC_RELATION:
    +!GovernorOf(right.1.head,"ANY")
    +CreateRelationBetween(right.1.head,trigger.1,"COD_V")
    =>AddRelationInGraph()
    =<ClearStoredRelations()

Here, `right.1.head` is `right.1.4`: the fourth element of the sub-automaton, which
is the first element of the right context. The name replaces a number at its own
level of the dot notation: it must follow the position of the sub-automaton in the
context (`right.head` would be `right.4`, the fourth element of the right context).
The names are shared by all the sub-automatons of the rules file: if two of them
define the same name, the first definition is used.

A constraint holds if its function returns true for its element(s), and a
negative constraint (`+!Constraint(...)`) if it returns false.

A constraint on an optional element that is absent from the match is ignored:
it holds, negative or not, and its function is not called. For example, the
following rule matches `c a` as well as `b c a`:

    a:b? c::TYPE:
    +Constraint(left.1,"value")
    +OtherConstraint(left.1,left.2)

When the optional element is present, the constraints on it are checked. If one
of them fails, the element is not part of the match: here, the rule matches
`c a` within `b c a` (without `b`), as it would if `b` were absent. A constraint
whose function has an effect (as `CreateRelationBetween`) does not have it when
one of its elements is absent.

!!! note "Rules written for LIMA 3.2 and before"
    A binary constraint on an absent optional element was ignored only when this
    element came after the other one in the order the automaton matches them
    (the trigger, then the left context from right to left, then the right
    context from left to right). Otherwise, the rule did not match
    ([#23](https://github.com/aymara/lima/issues/23)). Unary constraints and
    constraints with the trigger were already ignored on an absent element.
    Besides, a constraint could compare with an element matched on a path the
    automaton had abandoned: in `a::b? c:`, with a constraint on `right.1` and
    `right.2`, when the token after `a` could be `b` or `c` (as in
    `a::$PUNCT? $PUNCT:` on `a ( )`), this token matched as `b`, then
    rejected, was still compared with itself as `c`.

The actions are defined following the constraints (or in the following lines) by a `=` followed by a `>` or `<` sign and the function name.
* `=>DoSomething()` indicates that the _DoSomething_ action will be executed in case of successful matching of the rule;
* `=<Otherwise() indicates that the _Otherwise_ action will be taken in case of failure.

As with constraints, a complement can be passed to the function.

Some actions, like `SetEntityFeature`, take an element of the rule as first
argument, with the same index as the constraints. The action applies to this
element and to all the elements it contains: `right.1` designates all the
elements of a group or sub-automaton that is the first element of the right
context, `right.1.3` its third element, and `right` the whole right context.
`=>SetEntityFeature(right.1.2,"numyear")` sets the year in
`@month:@numday:(,? @numyear)?:DATE:`, `=>SetEntityFeature(trigger.1,"day")`
(or `trigger`) the day in the trigger. Only numeric indexes are allowed in
actions: the named indexes of the sub-automatons (`right.1.head`) and `first`,
`last`, `next` and `current` designate nothing.

!!! note "Rules written for LIMA 3.2 and before"
    The actions designated some elements differently from the constraints, and
    now use the same index:

    * the single token or gazeteer of a context was `left` or `right` (now also
      `left.1` or `right.1`), and `trigger.1` designated nothing;
    * when a group or a sub-automaton was the whole context, its elements had no
      group level (`right.2` for `right.1.2`): such actions must be updated, as
      they no longer apply to any token;
    * an argument designated all the elements whose index starts with it:
      `right.1` also designated `right.10` to `right.19`.

### Constraints and actions in Python

Constraints and actions can be written in Python, with no C++ library to
compile. Two functions call them; their complement names the Python function,
as `module:function` (or `module.function`):

```
@Iban::@IbanPart{2-7}:IBAN:
+PythonConstraint(trigger.1,"banking:is_country_code")
+PythonConstraint(trigger.1,right.1,"banking:same_block")
=>PythonAction("banking:check_and_normalize")
```

* `PythonConstraint`, with one or two elements of the rule, calls the function
  with one or two tokens, in the order of the rule. The constraint holds if
  the function returns a true value.
* `PythonAction`, with no element, calls the function with the match when the
  rule succeeds. The function can read
  and change `match.features`, the features of the entity that
  `CreateSpecificEntity` creates next: put it before `CreateSpecificEntity`
  (the default action is added after the actions of the rule). It rejects the
  match by returning `False`; any other value, `None` included, accepts it.

```python
# banking.py
def is_country_code(token):
    return token.text[:2].isalpha() and token.text[:2].isupper()


def same_block(first, second):
    return second.position == first.position + first.length + 1


def check_and_normalize(match):
    iban = "".join(t.text for t in match.tokens)
    digits = "".join(str(int(c, 36)) for c in iban[4:] + iban[:4])
    if int(digits) % 97 != 1:
        return False  # not an IBAN: no entity
    match.features["value"] = iban
```

The functions receive simple Python objects (not the `aymara.lima` classes):

| Object | Attributes |
|--------|------------|
| token | `text`, `lemma`, `pos` (the micro category, e.g. `NOUN`; the lemma and `pos` are empty before the part-of-speech tagging), `position` (in characters, from 1), `length` |
| match | `text`, `type` (e.g. `Banking.IBAN`), `language` (the media, e.g. `ud-eng`), `position`, `length`, `tokens` (the tokens kept in the match), `features`, `stored_features` |

`match.features` is a dictionary of the features of the entity, their values
being strings. It starts with `value`, the normalized form of the entity (shown
as `NE-value` in the CoNLL-U output), and the features set by the actions run
before. Its changes are applied to the entity, whose features appear in the
CoNLL-U output as `NE-<name>=<value>`: a removed key removes the feature, and a
value is stored according to its type: `str`, `int`, `float`, `datetime.date`
and `datetime.time` (others, and `value` always, are stored as strings).

`match.stored_features` is a read-only dictionary of the features stored for
the normalization actions by `SetEntityFeature` and the like (`=>SetEntityFeature(right.1,"year")`
stores the year): a Python action can compute the entity's features from them.
They stay stored: `NormalizeEntity` adds them to the entity and clears them.

The module is imported once, at the first call, from the Python path
(`PYTHONPATH`) and the directories of the [ModEx packages](../guides/writing-a-modex.md#packaging-and-installing-a-modex):
a package can thus hold its Python modules next to its configuration file.
An exception in a function is logged once with its traceback, and makes the
constraint fail or rejects the match. Python is not needed to compile the
rules, only to analyze texts with them:

* in a Python program using `aymara.lima`, the functions run in its
  interpreter, with its modules (those of its virtual environment included);
* in `analyzeText` or another program, LIMA starts a Python interpreter at the
  first call. Its library is the one already loaded in the process if any
  (some LIMA libraries can be linked with one), otherwise the one named by the
  `LIMA_PYTHON_LIBRARY` environment variable
  (e.g. `/usr/lib/x86_64-linux-gnu/libpython3.12.so.1.0`, or
  `/Library/Frameworks/Python.framework/Versions/3.12/Python` on macOS),
  otherwise the most recent `libpython3.X` found (`python3.dll` on Windows).
  The packages of the activated virtual environment (`VIRTUAL_ENV`) are added
  to its path when it matches the version of this library; otherwise, use
  `PYTHONPATH`.

A function can be called several times for a match, and a constraint also
while trying matches that finally fail: the functions should have no side
effects. They hold Python's global interpreter lock: they are called one at a
time, even when several texts are analyzed in parallel.

## Other syntax elements

The use of an escape character (\\) allows to introduce in the definition of units the reserved characters of the format `() [] {} ^ | @ $ &`, without them being interpreted.

To allow to make more structured and readable rules files, the following syntax elements are defined:
* Lines starting with `#` are comments (a `#` not at the beginning of the line is not interpreted as a comment);
* `include <file name>` (or more file names, separated by commas) allows the inclusion of external rules files. These files are interpreted completely independently: for example, the classes defined in included files are not accessible in the including file;
* `use <file name>` (or more file names, separated by commas) allows to include definitions of external word classes;
* `use subautomatons <file name>` (or more file names, separated by commas) allows to include definitions of external subautomatons (see [Subautomatons](#subautomatons));

## Rules formal specification

This section presents the EBNF grammar describing formaly the rules format.

     <definition> :: = {<rule>}
     <rule> :: = <trigger> ":" <leftContext> ""
                           <rightContext> ":" <type> ":" <normalizedForm>
                           [<constraint> *] [<action> *]
     <trigger> :: = ["["] <simpleUnit> ["]"]
     <leftContext> :: = {<item>}
     <rightContext> :: = {<item>}
     <type> :: = <string> [<class>]
     <normalizedForm> :: = <string>
     <constraint> :: = "+" <functionName> "(" <eltIndex> [, <eltIndex>]
                           [, "\" "<String>" \ ""] ")"
     <action> :: = "=" <actionAppl> <functionName>
                           "(" ["\" "<String>" \ ""] ")"
     <functionName> :: = <string>
     <actionAppl> :: = ">" | "<"
     <eltIndex> :: = <part> "." <index>
     <part> :: = "trigger" | "left" | "right"
     <index> :: = <integer>
     <item> :: = ["["] [<preModifier>] <complexUnit>
                           [<postModifier>] ["]"]
     <complexUnit> :: = <simpleUnit> | <Group> | <alternative>
     <group> :: = "(" <complexUnit> * ")"
     <alternative> :: = "(" <complexUnit> ("|" <complexUnit>) + ")"
     <simpleUnit> :: = ["&"] <generalizedWord>
     <generalizedWord> :: = <simpleWord> [<class>] | <category> |
                           <class> | <Tstatus> | <regex>
     <regex> :: = 're"' <regular expression> '"'
     <preModifier> :: = "^"
     <postModifier> :: = "?" | "{" <cardinality> "-" <cardinality> "}"
     <cardinality> :: = <integer> | n '|' N '
     <simpleWord> :: = <NoSpaceString> | "*"
     <category> :: = "$" <string>
     <class> :: = "@" <string>
     <Tstatus> :: = "" t_ "<string> 

## Limitations

### Limits on rules expressiveness

The formalism defined here do not express:
* Grouping several properties for a single unit: the current formalism does not allow to  specify that a unit must be of several types at once (one can not express that a unit must be a word beginning with a uppercase letter and also a proper noun). One can only add that into constraints.
* The negation of a group of words: the negation of a complex group of words (succession or alternative) introduces additional problems because it cannot be (for a logic theory reason) handled just as the  application of the property negation on each element, but this is how it is currently implemented. Thus the result is undefined;
  * For alternatives: the expression _not(a | b)_ is interpreted as _(not(a) | not(b))_, which is false;
  * For groups: the expression _not(a b)_ is interpreted as _(not(a) not(b))_ when it should be interpreted as _(not(ab)|a not(b))_;

## Examples of rules

Here is an example of a few simple rules for the recognition of the names of French newspapers:
    
     Libération:::ORGANIZATION:
     Monde:Le:Diplomatique:ORGANIZATION:
     Monde:Le:de l'Éducation:ORGANIZATION:
     Monde:Le::ORGANIZATION:
     Courrier::International:ORGANIZATION:
     Canard::Enchaîné:ORGANIZATION:  

Another example of more complex rules for the recognition of names of people: 

     @Firstname:[(@Title|@FunctionTitle)?]:((de|da|le)? t_capital_1st){1-2}:PERSON:
    t_capital_1st:[(@Title|@FunctionTitle)]:t_capital_1st{0-2}:PERSON:

The first rule is triggered on a first name (the list of first names is explicitly defined in the rules file). The left context optionaly contains a title (Mr, Mrs, Dr, ...) or a function name (Chairman, MP, ...), which is not kept in the rule result. The right context must be composed of one or two capitalized words, possibly preceded by "de", "da" or "le".

The second rule recognizes the names of persons introduced by titles or function names, but without a first name.

You will find numerous other examples in the [lima_linguisticdata](https://github.com/aymara/lima/tree/master/lima_linguisticdata) subproject sources.
