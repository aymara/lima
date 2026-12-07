# Dumpers and handlers

The results of an analysis are written by two cooperating kinds of objects:

- **dumpers** are [process units](../reference/process-units/dumpers.md) of
  the pipeline (`ConllDumper`, `BowDumper`, `TextDumper`, …). They know the
  analysis data and *format* it;
- **handlers** belong to the *client* that runs the analysis (`analyzeText`,
  the Python module, `limaserver`, your program). They *receive* the formatted
  output and decide where it goes: a stream, a file, a string returned to the
  caller, an object rebuilt from a binary format…

This separation lets the same pipeline write its CoNLL-U on the standard
output of `analyzeText`, in the string returned by the Python API or in the
answer of the HTTP server, without changing the dumper.

## How a dumper finds its output

A dumper deriving from `AbstractTextualAnalysisDumper` (all the usual ones)
gets its output stream from `AbstractTextualAnalysisDumper::initialize()`,
called at each analysis. The destination is the first one available in this
order (see the [dumper parameters](../reference/process-units/dumpers.md#abstracttextualanalysisdumper)):

1. **the handler** named by the `handler` parameter, *if the client gave a
   handler of this name to the analysis*. If it did not, a warning (`handler …
   has not been given to the core client`) is logged and the next destinations
   are tried;
2. the file named by the analysis metadata entry given by
   `temporaryFileMetadata`;
3. the file given by `outputFile`;
4. the input file name (the `FileName` metadata), without its extension if
   `stripInputSuffix` is true, followed by `outputSuffix`;
5. as a last resort, a file named `output` in the current directory, with an
   error in the log.

`append` chooses between appending to the files and replacing them.

For example, `lima-lp-ud.xml` defines:

```xml
<group name="conllDumper" class="ConllDumper">
  <param key="handler" value="simpleStreamHandler"/>
  ...
</group>
<group name="textDumper" class="TextDumper">
  <param key="outputSuffix" value=".out"/>
  <param key="handler" value="simpleStreamHandler"/>
  ...
</group>
<group name="conllDumperToFile" class="ConllDumper">
  <param key="outputSuffix" value=".conll"/>
  ...
</group>
```

`conllDumper` writes to the `simpleStreamHandler` handler. `textDumper` does
too when the client provides this handler, and writes to `<input>.out`
otherwise. `conllDumperToFile` always writes to `<input>.conll`.

## The handler side

### The interface

A handler implements `Lima::AbstractAnalysisHandler`
(`lima_common/src/common/Handler/AbstractAnalysisHandler.h`):

| Method | Called |
| --- | --- |
| `startAnalysis()` | when a dumper opens its output on the handler |
| `handle(const char* buf, int length)` | for each chunk of bytes the dumper writes |
| `endAnalysis()` | when the dumper is done with its output |

The dumper does not call these methods itself: it writes on a `std::ostream`
returned by a `DumperStream` (`lima_common/src/common/MediaProcessors/DumperStream.h`).
For a handler, `DumperStream` calls `startAnalysis()` when it is created,
forwards the stream buffer to `handle()` (through a `HandlerStreamBuf`), and
flushes then calls `endAnalysis()` when it is destroyed, at the end of the
dumper's `process()`. A handler receiving the output of several dumpers, or
of several analyses, thus sees several `startAnalysis()`/`endAnalysis()`
pairs.

The usual handlers derive from `AbstractTextualAnalysisHandler`
(`lima_linguisticprocessing/src/linguisticProcessing/client/AnalysisHandlers/`),
which adds `setOut(std::ostream*)`, the stream where they write:

| Class | Use |
| --- | --- |
| `SimpleStreamHandler` | copies the bytes to its output stream: the text formats (CoNLL-U, XML, text) |
| `BowTextWriter` | reads the binary bag-of-words of a `BowDumper` and writes it as text |
| `BowTextHandler` | rebuilds the bag-of-words text, available to the client after the analysis |
| `BowDocumentHandler` | rebuilds a bag-of-words document |
| `LTRTextHandler` | rebuilds the LTR text of an `LTRDumper` |
| `MetaDataHandler` | reads the metadata written by a `MetaDataDumper` |
| `EventHandler` | rebuilds the events of an `EventDumper` or an `EventTemplateDataDumper` (see [event analysis](../reference/process-units/events.md)) |

### Handlers in the configuration

Handlers are created by the client, but their *class* can be given by the
configuration: a group of the `Resources` module of the media configuration
whose name is the handler name, e.g. in `lima-lp-ud.xml`:

```xml
<group name="simpleStreamHandler" class="SimpleStreamHandler"/>
<group name="fullXmlSimpleStreamHandler" class="SimpleStreamHandler"/>
<group name="bowTextWriter" class="BowTextWriter"/>
```

Handler classes are registered as `AbstractResource` factories
(`SimpleFactory<AbstractResource,SimpleStreamHandler>`), so
`createAnalysisHandler()` (`client/AnalysisHandlers/PipelineHandlers.h`)
creates them by name and initializes them with the parameters of their group.
Without a group of this name, it uses the built-in class of the usual names
(`simpleStreamHandler`, `fullXmlSimpleStreamHandler`,
`xmlSimpleStreamHandler`, `bowTextWriter`, `bowTextHandler`,
`ltrTextHandler`, `bowDocumentHandler`, `metaDataHandler`, `eventHandler`).
`pipelineHandlers()` lists the handlers named by the dumpers of a pipeline,
its sub-pipelines included.

### Giving handlers to the analysis

The client passes its handlers to
`AbstractLinguisticProcessingClient::analyze()` as a map from handler name to
handler:

```cpp
#include "linguisticProcessing/client/AnalysisHandlers/SimpleStreamHandler.h"

std::ostringstream result;
Lima::LinguisticProcessing::SimpleStreamHandler handler;
handler.setOut(&result);
std::map<std::string, Lima::AbstractAnalysisHandler*> handlers = {
    {"simpleStreamHandler", &handler}};
client->analyze(text, metaData, "deepud", handlers);
// result.str() holds what the dumpers with handler=simpleStreamHandler wrote
```

The core client stores this map in the `AnalysisHandlerContainer` data of the
`AnalysisContent`, where `AbstractTextualAnalysisDumper::initialize()` looks
the handlers up by name. A handler absent from the map is not an error: the
dumpers naming it fall back to their file parameters.

The LIMA clients set their handlers this way:

- **`analyzeText`**: each `-d`/`--dumper` value is a handler name or one of
  the aliases `text` (`simpleStreamHandler`, the default), `fullxml`
  (`fullXmlSimpleStreamHandler`), `bow` (`bowTextWriter`), `bowh`
  (`bowTextHandler`), `ltr` (`ltrTextHandler`) and `event`
  (`eventHandler`). The handlers are created with `createAnalysisHandler()`;
  a warning tells when no dumper of the pipeline writes to one of them.
  Their output is the standard output, or the input file name followed by a
  suffix given with `-o <dumper>:<suffix>` (`-o <dumper>:stdout` for the
  standard output). `bow` writes by default to `<input>.bin`. `bowh` and
  `ltr` are printed on the standard output at the end of the run, `event` is
  not printed. See
  [the command line](../usage/cli.md).
- **`LimaAnalyzer`** (the C++ class behind the [Python module](../usage/python.md)):
  it creates the handlers named by the dumpers of the pipeline, plus
  `simpleStreamHandler`, whose output is the string returned by the
  analysis. The other handlers' output is discarded.
- **`limaserver`**: it gives `simpleStreamHandler`, whose output is the HTTP
  answer, and `se`.

## Writing a handler

1. Derive from `AbstractTextualAnalysisHandler` and implement
   `startAnalysis()`, `handle()` and `endAnalysis()` (and `init()` to read
   parameters from the configuration group).
2. Register it, in its `.cpp` file:

    ```cpp
    SimpleFactory<AbstractResource, MyHandler> myHandlerFactory("MyHandler");
    ```

3. Declare it in the `Resources` module of the media configuration:
   `<group name="myHandler" class="MyHandler"/>`, and set the `handler`
   parameter of the dumper to `myHandler`.
4. Give it to the analysis: `analyzeText -d myHandler`, or add it to the
   handlers map of your own client.

A new output format usually needs a new *dumper* instead, writing to an
existing handler (`simpleStreamHandler`): see
[Writing a component](components.md).
