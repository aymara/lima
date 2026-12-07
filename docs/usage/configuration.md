# Configuring LIMA

LIMA's behavior is driven by XML configuration files and by compiled
linguistic resources. To customize them, do not edit the installed files:
copy the ones you want to change to your own directories and put these
directories first in the search paths.

## Search paths

LIMA does not read its configuration and resources from a single directory
but from a list of directories. **Each file is searched on its own** in this
list, and the first directory containing it wins. A directory of the list can
thus contain only the few files you changed: the other ones are still found
further in the list.

For example, with:

```bash
export LIMA_CONF=$HOME/lima/conf:/usr/share/config/lima
```

`$HOME/lima/conf` can contain only your own `lima-lp-ud-eng.xml`. It is used
instead of the installed one, while all the other configuration files
(`lima-common.xml`, `lima-lp-ud.xml`, …) are loaded from
`/usr/share/config/lima`.

The lists are separated by colons (`:`), or by semicolons (`;`) on Windows.

### Configuration files

The configuration directories are, in this order:

1. the directories of the `LIMA_CONF` environment variable;
2. `$XDG_DATA_HOME/lima/config` (`~/.local/share/lima/config` if
   `XDG_DATA_HOME` is not defined), if it exists;
3. only if none of the above gave a directory: the installed configuration,
   `$LIMA_DIST/share/config/lima` if it exists, else
   `/usr/share/config/lima`;
4. the directories of the installed
   [ModEx packages](../guides/writing-a-modex.md#packaging-and-installing-a-modex)
   (`$XDG_DATA_HOME/lima/modex/<Name>` and the ones of the `LIMA_MODEX`
   environment variable).

!!! warning
    As soon as `LIMA_CONF` is set, the installed configuration is not searched
    anymore: put it at the end of the variable, as in the example above.
    Otherwise, LIMA only finds the files of your directories.

### Resources

Resources (dictionaries, compiled rules, language models) are searched in:

1. `$XDG_DATA_HOME/lima/resources` (`~/.local/share/lima/resources` if
   `XDG_DATA_HOME` is not defined), if it exists. This is where
   [`lima_models.py`](models.md) installs the models;
2. the directories of the `LIMA_RESOURCES` environment variable or, if it is
   not set, the installed resources, `$LIMA_DIST/share/apps/lima/resources` if
   it exists, else `/usr/share/apps/lima/resources`;
3. the `resources` subdirectories of the installed
   [ModEx packages](../guides/writing-a-modex.md#packaging-and-installing-a-modex).

Because the models directory comes first, a stale file there hides the one of
your own directories (and the ones of the ModEx packages): check it first when
a resource you changed seems to be ignored.

### Command line options

The `--config-dir` and `--resources-dir` options of
[`analyzeText`](cli.md) and `limaserver` also take a list of directories, but
they *replace* the lists above instead of being added to them: give all the
directories needed, the installed ones included. For example:

```bash
analyzeText --config-dir=$HOME/lima/conf:/usr/share/config/lima ...
```

The directories of the installed ModEx packages are still added at the end
of both lists.

In Python, the `user_config_path` and `user_resources_path` arguments of
[`aymara.lima.Lima`](python.md) are searched before `LIMA_CONF` and
`LIMA_RESOURCES`, which are themselves searched before the configuration and
resources of the package.

### Example

```bash
install -d ~/MyLima/conf ~/MyLima/resources
export LIMA_CONF=~/MyLima/conf:/usr/share/config/lima
export LIMA_RESOURCES=~/MyLima/resources:/usr/share/apps/lima/resources
```

Then copy to `~/MyLima/conf` only the configuration files you want to change,
and to `~/MyLima/resources` only the resources you rebuilt.

The log configuration files (`log4cpp.properties`) are an exception to the
"first found wins" rule: the ones of all the configuration directories are
merged (see
[`log4cpp.properties`](../reference/configuration-files.md#log4cppproperties)).
The plugins lists (`plugins/` subdirectory) of all the configuration
directories are also all loaded.

## Example: removing a step

Suppose you do not need the named entities extracted by the English
pipeline. Copy `lima-lp-ud-eng.xml` to `~/MyLima/conf` and comment out this
line in the `deepud` group of the `Processors` module:

```xml
<item value="SpecificEntitiesModexAfterPos"/>
```

Note that dependencies between process units are not checked: deactivating a
unit needed by a later one can make the analysis fail. For a one-off test, the
`--inactive-units` option of [`analyzeText`](cli.md) does the same without
editing any file.

## Troubleshooting

If your configuration files seem to be ignored, another file is probably found
first. Set the `LIMA_SHOW_CONFIG_PATH` environment variable to a non-empty
value to print the list of searched directories:

```bash
LIMA_SHOW_CONFIG_PATH=1 analyzeText -l ud-eng -p deepud --meta udlang:eng-UD_English-MERGE file.txt
```

## Going further

- The [configuration files reference](../reference/configuration-files.md)
  describes all the files and their structure.
- The [process units reference](../reference/process-units/index.md) lists the
  parameters of each unit.
- [Writing a ModEx](../guides/writing-a-modex.md) shows how to add your own
  extraction rules.
