# Linux build and test environment matching CI (ubuntu-24.04 + tools/ci/apt-packages.txt).
#   docker build -f tools/ci/Dockerfile -t open-work-work-ci .
#   docker run --rm -v "$PWD:/src" -w /src open-work-work-ci make test
FROM ubuntu:24.04
LABEL org.opencontainers.image.source="https://github.com/saschb2b/open-work-work"
LABEL org.opencontainers.image.description="Open Work Work Linux build and test dependencies"
COPY tools/ci/apt-packages.txt /tmp/apt-packages.txt
RUN apt-get update \
    && grep -v '^#' /tmp/apt-packages.txt | xargs env DEBIAN_FRONTEND=noninteractive \
        apt-get install -y --no-install-recommends \
    && rm -rf /var/lib/apt/lists/* /tmp/apt-packages.txt
