# Event analysis process units

The EventAnalysis library (plugin `lima-lp-eventanalyzer`) extracts *events*
from the analyzed text: an event is a set of entities, each one in a *role*
(e.g. the person, the place and the mention of a birth). It provides two
families of units:

- the **event templates**, filled by [ModEx rules](../modex-rules.md): the
  rules recognize the event and put its elements in the roles of a template,
  the templates of a same event are then merged;
- the older **segmentation-based** units, which group the entities of the
  paragraphs around the mentions of events.

!!! note
    No pipeline of the LIMA distribution uses these units: add them to a
    pipeline of your own configuration (see
    [Configuring LIMA](../../usage/configuration.md)), as in the example below.

## Event templates

The rules fill the templates with three actions (see
[Constraints and actions](../modex-rules.md#constraints-and-actions)):

| Action | Effect |
| --- | --- |
| `AddTemplateElement(element,"role")` | adds the element of the match to the role of the current template, with the type of the entity recognized on it |
| `AddTemplateElement(element,"role,Group.TYPE")` | the same, with the given entity type (needed when the element is not an entity, e.g. the trigger) |
| `CreateEventTemplate("type")` | gives its type to the current template and starts a new one |
| `ClearEventTemplate()` | empties the current template, on failure of the rule |

Write `AddTemplateElement` as an action (`=>`), not as a constraint (`+`): see
the note on actions in [ModEx rules](../modex-rules.md#constraints-and-actions).
The templates are stored in the `EventTemplateData` data of the analysis.

### Example

This example, tested on the `ud-eng` media, extracts the births of
`John Smith was born in Paris.` with two rules: one gives the person, the other
one the place. Each one creates a `birth` template, and `EventTemplateMerging`
merges them into one event.

The rules (`Events/birth.rules`, see below to compile them):

```text
set encoding=utf8
using groups Person,Location,Event

# the person and the mention of the birth
born:<Person.PERSON> *{0-2}::Event.EVENT:
=>AddTemplateElement(left.1,"person")
=>AddTemplateElement(trigger,"birth,Event.EVENT")
=>CreateEventTemplate("birth")
=<ClearEventTemplate()

# the place and the mention of the birth: another template
<Location.CITY>:born in::Event.EVENT:
=>AddTemplateElement(trigger,"place")
=>AddTemplateElement(left.1,"birth,Event.EVENT")
=>CreateEventTemplate("birth")
=<ClearEventTemplate()
```

The configuration groups below are *added* to copies of the installed
`lima-lp-ud-eng.xml` and `lima-analysis.xml`, put in your own configuration
directory: a file found there replaces the installed file of the same name as
a whole (see [search paths](../../usage/configuration.md#search-paths)), so a
file holding only these groups would lose the `deepud` pipelines.

In the `Resources` module of `lima-lp-ud-eng.xml`, the template definition and
the compiled rules:

```xml
<group name="birthTemplate" class="EventTemplateDefinition">
  <param key="templateName" value="Birth"/>
  <param key="templateMention" value="birth"/>
  <map name="templateElements">
    <entry key="birth" value="Event.EVENT"/>
    <entry key="person" value="Person.PERSON"/>
    <entry key="place" value="Location.CITY"/>
  </map>
</group>
<group name="birthRules" class="AutomatonRecognizer">
  <param key="rules" value="Events/birth.bin"/>
</group>
```

In its `Processors` module, the units and a pipeline running them after the
entities recognition:

```xml
<group name="deepud-events" class="ProcessUnitPipeline">
  <list name="processUnitSequence">
    <item value="RnnTokenizer"/>
    <item value="RnnTokensAnalyzer"/>
    <item value="RnnDependencyParser"/>
    <item value="SpecificEntitiesModexAfterPos"/>
    <item value="birthFilling"/>
    <item value="birthMerging"/>
    <item value="eventXmlLogger"/>
  </list>
</group>
<group name="birthFilling" class="EventTemplateFilling">
  <param key="eventTemplate" value="birthTemplate"/>
  <param key="automaton" value="birthRules"/>
  <param key="applyOnGraph" value="PosGraph"/>
  <param key="useSentenceBounds" value="no"/>
</group>
<group name="birthMerging" class="EventTemplateMerging">
  <param key="eventTemplate" value="birthTemplate"/>
</group>
<group name="eventXmlLogger" class="EventTemplateDataXmlLogger">
  <param key="handler" value="simpleStreamHandler"/>
</group>
```

A new pipeline is also declared in the `pipelines` group of
`lima-analysis.xml`:

```xml
<map name="deepud-events">
  <entry key="ud-eng" value="deepud-events"/>
</map>
```

With these files in a configuration directory searched before the installed
one, `analyzeText -l ud-eng --meta udlang:eng-UD_English-MERGE -p deepud-events
birth.txt` gives:

```xml
<events>
  <event id="1" w="0" main="0" type="birth">
    <entities>
      <entity role="birth" type="Event.EVENT">
        <entityOccurrence pos="16" len="4" string="born" norm="">born</entityOccurrence>
      </entity>
      <entity role="person" type="Person.PERSON">
        <entityOccurrence pos="1" len="10" string="John Smith" norm="John Smith">John Smith</entityOccurrence>
      </entity>
      <entity role="place" type="Location.CITY">
        <entityOccurrence pos="24" len="5" string="Paris" norm="Paris">Paris</entityOccurrence>
      </entity>
    </entities>
  </event>
</events>
```

Without `birthMerging`, the output has two `birth` events, one with the
person and one with the place.

!!! note "Compiling the rules"
    `compile-rules` knows only the entity types declared in the `entities`
    module of `lima-common.xml`, and the installed one declares none of the
    named entities types. To compile the rules above, use a copy of
    `lima-common.xml` whose `entities` module includes them:

    ```xml
    <module name="entities">
      <group name="include">
        <list name="includeList">
          <item value="SpecificEntities-modex.xml/entities"/>
        </list>
      </group>
    </module>
    ```

    and put its directory first in the `--configDir` of `compile-rules`:

    ```bash
    compile-rules --configDir=$HOME/lima/compile-conf:$HOME/lima/conf:/usr/share/config/lima \
        --language=ud-eng -obirth.bin birth.rules
    ```

    Then put `birth.bin` in an `Events` directory of a
    [resources directory](../../usage/configuration.md#resources).

### EventTemplateDefinition

**Class:** EventTemplateDefinition (a resource, in the `Resources` module)

**Role:** defines a type of event template: its roles, the entity type of each
one and how templates are merged.

**Inputs:**

| Parameter | Type | Description |
| --- | --- | --- |
| `templateName` | param | the name of the template (required) |
| `templateMention` | param | the *mention* of the event. It is both the type that `CreateEventTemplate` must give to the templates handled by `EventTemplateMerging`, and the role holding the mention of the event in them (by default, `EventTemplateMerging` removes the templates without an element in this role) |
| `templateElements` | map | the roles of the template, each one with its entity type (required) |
| `cardinalities` | map | the maximum number of elements of the roles, a positive integer; 1 for the roles not given. An element added to a full role is ignored, with an error in the log |
| `elementMapping` | map | for merging, the roles of a template (values, separated by commas) that can be merged with a role of another template (key) |

### EventTemplateFilling

**Class:** EventTemplateFilling

**Role:** applies rules that fill event templates, as
[`ApplyRecognizer`](entities.md), whose parameters it takes (`automaton`,
`applyOnGraph`, `useSentenceBounds`…). The difference with `ApplyRecognizer`
is that the actions of the rules know the template definition, and thus the
cardinalities of its roles. Without it (rules applied by `ApplyRecognizer`),
each role has a cardinality of 1.

**Inputs:**

| Parameter | Type | Description |
| --- | --- | --- |
| `eventTemplate` | param | the name of the `EventTemplateDefinition` resource |

**Effects:** creates or fills the `EventTemplateData` data.

### EventTemplateMerging

**Class:** EventTemplateMerging

**Role:** merges the templates of the analysis whose type is the
`templateMention` of the definition and which are compatible: close enough,
and with the same elements in their common roles (or in the roles of the
`elementMapping`), the merged roles staying within their cardinalities. Then
removes the templates that lack a mandatory element.

**Inputs:**

| Parameter | Type | Description |
| --- | --- | --- |
| `eventTemplate` | param | the name of the `EventTemplateDefinition` resource. Required: without it, or if the resource does not exist, an error is logged and LIMA crashes when initializing the unit |
| `mandatoryElements` | list | the roles a template must have to be kept |
| `optionalMention` | param | `true`: the role of the `templateMention` is not mandatory (by default, it is) |
| `maxCharCompatibleEvents` | param | the maximum distance, in characters, between two merged templates (default 200) |
| `useSentenceBounds` | param | `true`: only merge the templates of the same sentence (default `false`) |
| `sentenceBoundsData` | param | the sentence bounds data used then (default `SentenceBoundaries`) |

**Preconditions:** the `EventTemplateData` data.

### EventTemplateDataXmlLogger

**Class:** EventTemplateDataXmlLogger

**Role:** writes the event templates in XML (see the example above). It is a
[dumper](dumpers.md#abstracttextualanalysisdumper): it takes its parameters
(`handler`, `outputSuffix`…).

**Inputs:**

| Parameter | Type | Description |
| --- | --- | --- |
| `eventTemplateData` | param | the data holding the templates (default `EventTemplateData`) |

### EventTemplateDataDumper

**Class:** EventTemplateDataDumper

**Role:** writes the event templates in a binary format, read by the
`EventHandler` handler, which gives them to the client program with
`getEvents()` (`analyzeText -d event` creates this handler but does not print
its events). It is a
[dumper](dumpers.md#abstracttextualanalysisdumper).

**Inputs:**

| Parameter | Type | Description |
| --- | --- | --- |
| `eventTemplateData` | param | the data holding the templates (default `EventTemplateData`) |

The information extraction dumpers (`BratDumper`, `BratJSONDumper`,
`XmlIEDumper`) also write the events of the templates whose definitions are
listed in their `eventTemplates` parameter.

## Segmentation-based units

These units come from earlier LIMA versions and rely on data that the `deepud`
pipelines do not produce (in particular the `ParagraphBoundaries` data): they
are kept for the legacy pipelines.

| Class | Role | Parameters |
| --- | --- | --- |
| `EventSegmentation` | segments the text around the entities, in the `EventSegmentationData` data | `graph`, `EventEntity`, `DateEntity`, `OtherEntities`, `EntitiesWeights` |
| `EventAnalyzer` | builds the events of the paragraphs, in the `EventData` data | the same ones |
| `SimpleEventBuilder` | builds an event from the given entities of each segment of a segmentation, in the `EventData` data | `segmentationData`, `segmentType`, `entities` |
| `EventDumper` | writes the `EventData` events to a handler (`EventHandler`) | `handler`, `traceFile` |
| `EventXmlLogger` | writes the events in XML | `eventData` (default `EventData`) and the dumper parameters |
| `EventDataDumper` | writes the events in a binary format | `eventData` (default `EventData`), `segmentationData` and the dumper parameters |
