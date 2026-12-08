# Docker image

Docker images are built by GitHub Actions from the LIMA sources and published
on Docker Hub. This is the easiest way to get the latest version of LIMA.

| Image | Content |
| --- | --- |
| [`aymara/lima-ubuntu22.04`](https://hub.docker.com/r/aymara/lima-ubuntu22.04) | LIMA on Ubuntu 22.04 |
| [`ghcr.io/aymara/lima`](https://github.com/aymara/lima/pkgs/container/lima) | LIMA on Debian 12 (GitHub Container Registry), built for releases only: tagged `<x.y.z>`, and `latest` for the latest release |

The Docker Hub image is tagged so that you can pin the exact code it
contains:

| Tag | Meaning |
| --- | --- |
| `latest` | Latest build of the `main` branch |
| `YYYYMMDD` | Build of `main` from that day |
| `sha-<commit>` | Build of that commit |
| `<x.y.z>` | Release `x.y.z` (`vx.y.z` up to 3.0.1), e.g. `4.0.1` |

Use `aymara/lima-ubuntu22.04:4.0.1` instead of `latest` in the commands below
to run the LIMA 4.0.1 release.

## Running LIMA in a container

```bash
docker pull aymara/lima-ubuntu22.04:latest
docker run -it --rm -v "$PWD":/data aymara/lima-ubuntu22.04:latest bash
```

The image does not include language models. Inside the container, install the
ones you need and analyze your files:

```bash
lima_models.py -i eng
analyzeText -l eng-UD_English-MERGE -p deepud /data/my-text.txt
```

To keep the models between runs, mount a volume on the models directory, e.g.
`-v lima-models:/root/.local/share/lima`.

## Running the LIMA server

The image also contains `limaserver`, an HTTP server exposing the analyzer
(port 8080 by default). Give it the language and the pipeline to load: the
language is the `ud-<code>` media of the model and the `udlang` metadata
selects the model, a treebank name as given by `lima_models.py` (see
`limaserver --help`):

```bash
docker run -p 8080:8080 -v lima-models:/root/.local/share/lima \
    aymara/lima-ubuntu22.04:latest \
    limaserver --language ud-eng --pipeline deepud \
        --meta udlang:eng-UD_English-MERGE
```

The model must already be installed in the `lima-models` volume (see above),
or use [Docker Compose](#docker-compose), which installs it for you. Then send
some text with the same language and pipeline:

```bash
curl "http://localhost:8080/?lang=ud-eng&pipeline=deepud" \
    --data-binary @file.txt
```

The answer is a JSON object whose `tokens` list holds the lines of the CoNLL-U
analysis.

## Docker Compose

The [`docker-compose.yml`](https://github.com/aymara/lima/blob/main/docker/docker-compose.yml)
file of the LIMA repository sets up the models volume, the data directory and
the server for you. Download it in a new directory:

```bash
mkdir lima && cd lima
curl -LO https://raw.githubusercontent.com/aymara/lima/main/docker/docker-compose.yml
```

Start the server:

```bash
docker compose up -d server
curl "http://localhost:8080/?lang=ud-eng&pipeline=deepud" \
    --data-binary @file.txt
```

On the first start, a `models` service downloads the model into the
`lima-models` volume; the next starts reuse it. Use the command line tools on
the files of the `data` subdirectory (mounted on `/data`, the working
directory of the containers) with the `lima` service:

```bash
cp my-text.txt data/
docker compose run --rm lima analyzeText -l eng-UD_English-MERGE -p deepud my-text.txt
docker compose run --rm lima lima_models.py -a     # the available models
docker compose run --rm lima                       # a shell in the container
```

Configure it with environment variables or a `.env` file next to
`docker-compose.yml`:

| Variable | Default | Meaning |
| --- | --- | --- |
| `LIMA_UDLANG` | `eng-UD_English-MERGE` | The model installed and served by the server (`lima_models.py -a` lists them) |
| `LIMA_IMAGE` | `aymara/lima-ubuntu22.04:latest` | The image, e.g. `aymara/lima-ubuntu22.04:3.2.0` to pin a release |
| `LIMA_PORT` | `8080` | The port of the server on the host |
| `LIMA_DATA` | `./data` | The host directory mounted on `/data` |

For example, a French server:

```bash
echo LIMA_UDLANG=fra-UD_French-MERGE > .env
docker compose up -d server
curl "http://localhost:8080/?lang=ud-fra&pipeline=deepud" \
    --data-binary @fichier.txt
```

To use your own configuration files, uncomment the `LIMA_CONF` and `./conf`
lines of `docker-compose.yml` and put the files in a `conf` directory next to
it (see below). `docker compose down` stops the server; add `-v` to also
delete the models volume.

## Custom configuration

To change LIMA's configuration inside the container, put your own
configuration files in a folder of the host, mount it in the container and make
the `LIMA_CONF` variable point to it, before the system configuration (see
[Configuring LIMA](../usage/configuration.md)):

```bash
docker run -it --rm -v "$PWD/my-conf":/my-conf \
    -e LIMA_CONF=/my-conf:/usr/share/config/lima \
    aymara/lima-ubuntu22.04:latest bash
```
